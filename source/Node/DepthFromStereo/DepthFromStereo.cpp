// Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
// SPDX-License-Identifier: BSD-3-Clause-Clear

#include "QC/Node/DepthFromStereo.hpp"
#include "QC/Infras/Memory/UtilsBase.hpp"
#include "svBuffer.h"
#include <unistd.h>

// JSON Schema (Draft 2020-12) bodies, embedded as raw strings.
// The full GetOptions() output structure:
//   version      — QCNODE_DFS_VERSION packed integer (compile-time)
//   config       — self-contained Draft 2020-12 schema with $defs so the user
//                  can paste `config` into JEdison standalone.
//   buffers      — inputs/outputs descriptors, derived from the already-
//                  parsed static config (DepthFromStereo_Config_t).
//   bufferIdMap  — logical buffer name -> globalBufferId mapping, taken
//                  from DepthFromStereo_Config_t::bufferMap (fixed IDs;
//                  there is no JSON key to override them today).
//
// Design notes:
//   - config.$defs carries staticConfig, schemaVersion.
//   - config.properties.static.$ref -> "#/$defs/staticConfig"
//   - DepthFromStereo has no processorType/coreId/socId concept at all:
//     ParseStaticConfig hardcodes processor = QC_PROCESSOR_MAX and
//     coreIds = {} unconditionally, so the schema has no socId
//     discriminator and no allOf branches.
//   - noiseOffsetPrimary/noiseOffsetAux/noiseScalePrimary/noiseScaleAux:
//     VerifyStaticConfig range-checks the DIFFERENTLY-NAMED keys
//     offsetPrimary/offsetAux/scalePrimary/scaleAux (which
//     ParseStaticConfig never reads), while the keys ParseStaticConfig
//     actually stores into m_config are read with no range check at all.
//     This is a pre-existing key-name mismatch in VerifyStaticConfig/
//     ParseStaticConfig, not introduced here; the schema below documents
//     the actual (unvalidated) runtime behavior of the keys that take
//     effect rather than the dead keys VerifyStaticConfig checks.
//   - imageSharpnessThreshold: VerifyStaticConfig's local default (0.0f)
//     differs from ParseStaticConfig's stored default (0.29f); the schema
//     documents the latter since that's the value actually used.
//   - "schemaVersion" and "type" are intentionally left out of "required":
//     VerifyStaticConfig never checks either one, so a config missing them
//     is accepted by VerifyAndSet today. Declaring them required would
//     make the schema reject configs the node actually accepts — "type"
//     keeps its "const" so a value, if present, must still be
//     "DepthFromStereo".

static const std::string DFS_STATIC_CONFIG_SCHEMA = R"json({
    "type": "object",
    "title": "DepthFromStereo Static Config",
    "required": ["name", "width", "height", "fps"],
    "additionalProperties": false,
    "properties": {
        "name":          { "type": "string", "minLength": 1,
                           "description": "Node unique name. Required by NodeConfigBase::VerifyAndSet (not by this node's own VerifyStaticConfig) to initialise the logger on the first call." },
        "type":          { "type": "string", "const": "DepthFromStereo",
                           "description": "Node type identifier. Always \"DepthFromStereo\" for this node." },
        "id":            { "type": "integer", "minimum": 0, "maximum": 255,
                           "description": "Node unique ID." },
        "schemaVersion": { "$ref": "#/$defs/schemaVersion" },
        "executeMode":   { "type": "string", "default": "sync", "enum": ["sync"],
                           "description": "Execution mode for ProcessFrameDescriptor. ParseStaticConfig hardcodes QC_EXECUTE_MODE_SYNC; there is no callback-driven async path at the static-config level." },
        "width":         { "type": "integer", "minimum": 1,
                           "description": "Frame width in pixels, shared by both primaryImage and auxiliaryImage inputs." },
        "height":        { "type": "integer", "minimum": 1,
                           "description": "Frame height in pixels, shared by both inputs." },
        "fps":           { "type": "integer", "minimum": 1,
                           "description": "Input frame rate. VerifyStaticConfig rejects an omitted/zero value, so this is effectively required despite ParseStaticConfig's unreachable 30 fallback." },
        "format":        { "type": "string", "default": "nv12", "enum": ["nv12","nv12_ubwc"],
                           "description": "Input image format for both primaryImage and auxiliaryImage." },
        "disparityFormat": { "type": "integer", "enum": [0], "default": 0,
                           "description": "Disparity map output format. Only DISP_FORMAT_P012_LA_Y_ONLY (0) exists today (DISP_FORMAT_MAX = 1)." },
        "confidenceOutputEn": { "type": "boolean", "default": true,
                           "description": "Enable the disparityConfidence output buffer. When false, only disparityMap is emitted." },
        "processingMode": { "type": "integer", "enum": [0,1,2], "default": 0,
                           "description": "0 = AUTO, 1 = DL, 2 = SGM (ProcessingMode_e)." },
        "noiseOffsetPrimary": { "type": "number", "default": 0.0,
                           "description": "Primary-image noise offset. Not range-checked by VerifyStaticConfig today (see file-level note above)." },
        "noiseOffsetAux": { "type": "number", "default": 0.0,
                           "description": "Auxiliary-image noise offset. Not range-checked by VerifyStaticConfig today (see file-level note above)." },
        "modelType":     { "type": "integer", "minimum": 0, "maximum": 4, "default": 1,
                           "description": "Model type used for disparity computation." },
        "modelSwitchFrameCount": { "type": "integer", "minimum": 0, "maximum": 255, "default": 10,
                           "description": "Minimum frames before a model switch. Not range-checked by VerifyStaticConfig." },
        "prevDisparityFactor": { "type": "number", "minimum": 0.5, "maximum": 2, "default": 1.0,
                           "description": "Previous-disparity smoothing factor." },
        "disparityMapPrecision": { "type": "integer", "enum": [0,1,2], "default": 0,
                           "description": "0 = FRAC_6BIT, 1 = FRAC_4BIT, 2 = INT (DispMapPrecision_e)." },
        "refinementLevel": { "type": "integer", "enum": [0,1,2], "default": 1,
                           "description": "0 = NONE, 1 = REFINED_L1, 2 = REFINED_L2 (RefinementLevel_e)." },
        "occlusionOutputEn": { "type": "boolean", "default": false,
                           "description": "Enable occlusion statistics in the underlying StereoDisparity config. Does not add a node-level output buffer." },
        "disparityStatsEn": { "type": "boolean", "default": false,
                           "description": "Enable disparity statistics tracking." },
        "rectificationErrorStatsEn": { "type": "boolean", "default": false,
                           "description": "Enable rectification error statistics." },
        "chromaProcEN":  { "type": "boolean", "default": false,
                           "description": "Enable chrominance processing." },
        "maskLowTextureEn": { "type": "boolean", "default": false,
                           "description": "Enable masking of low-texture regions." },
        "confidenceThreshold": { "type": "integer", "minimum": 0, "maximum": 255, "default": 210,
                           "description": "Minimum confidence threshold." },
        "disparityThreshold": { "type": "integer", "minimum": 0, "maximum": 255, "default": 64,
                           "description": "Maximum disparity threshold." },
        "noiseScalePrimary": { "type": "number", "default": 0.0,
                           "description": "Primary-image noise scaling factor. Not range-checked by VerifyStaticConfig today (see file-level note above)." },
        "noiseScaleAux": { "type": "number", "default": 0.0,
                           "description": "Auxiliary-image noise scaling factor. Not range-checked by VerifyStaticConfig today (see file-level note above)." },
        "rectificationErrTolerance": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.29,
                           "description": "Rectification error tolerance." },
        "segmentationThreshold": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.5,
                           "description": "Segmentation threshold for region detection." },
        "textureThreshold": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.167,
                           "description": "Texture threshold for feature detection." },
        "searchDirection": { "type": "integer", "enum": [0,1], "default": 0,
                           "description": "0 = L2R, 1 = R2L (SearchDirection_e)." },
        "initialPenalty": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.19,
                           "description": "Initial penalty for disparity propagation." },
        "edgePenalty":   { "type": "number", "minimum": 0, "maximum": 1, "default": 0.08,
                           "description": "Penalty applied to edges during matching." },
        "smoothnessPenalty": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.41,
                           "description": "Smoothness constraint penalty." },
        "neighbourPenalty": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.22,
                           "description": "Penalty based on neighbouring disparities." },
        "imageSharpnessThreshold": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.29,
                           "description": "Threshold for image sharpness checks." },
        "farAwayDisparityLimit": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.0,
                           "description": "Maximum disparity allowed for distant objects." },
        "disparityEdgeThreshold": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.43,
                           "description": "Threshold for disparity edge detection." },
        "matchingCostMetric": { "type": "integer", "minimum": 0, "maximum": 100, "default": 100,
                           "description": "Cost metric used in the matching algorithm." },
        "textureMetric": { "type": "integer", "minimum": 0, "maximum": 100, "default": 100,
                           "description": "Texture-based cost metric." },
        "edgeAlignMetric": { "type": "integer", "minimum": 0, "maximum": 100, "default": 100,
                           "description": "Edge alignment metric used in SGM." },
        "disparityVarianceMetric": { "type": "integer", "minimum": 0, "maximum": 100, "default": 100,
                           "description": "Variance metric used for disparity consistency." },
        "occlusionMetric": { "type": "integer", "minimum": 0, "maximum": 100, "default": 100,
                           "description": "Occlusion detection metric." },
        "disparityVarianceTolerance": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.36,
                           "description": "Tolerance for disparity variance checks." },
        "occlusionTolerance": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.5,
                           "description": "Tolerance for occlusion detection." },
        "refinementThreshold": { "type": "number", "minimum": 0, "maximum": 1, "default": 0.75,
                           "description": "Threshold for refinement steps." },
        "maxDisparityRange": { "type": "integer", "minimum": 16, "maximum": 92, "default": 64,
                           "description": "Maximum disparity range supported." }
    },
    "examples": [
        {
            "schemaVersion": "1.0.0",
            "type":          "DepthFromStereo",
            "id":            0,
            "name":          "dfs_front",
            "width":         1920,
            "height":        1024,
            "fps":           30,
            "format":        "nv12",
            "confidenceOutputEn": true
        }
    ]
})json";

// Shared $defs entry — referenced by staticConfig.schemaVersion via
// $ref: "#/$defs/schemaVersion".
static const std::string DFS_SCHEMA_VERSION = R"json({
    "type": "string",
    "const": "1.0.0",
    "description": "Config schema version. Fixed at \"1.0.0\" for this node revision."
})json";

// "config" wrapper — flat sub-tree composition: built from a single Load()
// of one literal (checked status), rather than many individual dotted-path
// Set() calls which give no error signal on failure.
static const std::string DFS_CONFIG_WRAPPER = R"json({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "type": "object",
    "required": ["static"],
    "additionalProperties": false,
    "properties": {
        "static": { "$ref": "#/$defs/staticConfig" }
    }
})json";

namespace QC
{
namespace Node
{

const NodeRegistrar<DepthFromStereo> g_registerDepthFromStereo{ QC_NODE_TYPE_EVA_DFS };

DepthFromStereo_Config::DepthFromStereo_Config()
{
    this->imageFormat = QC_IMAGE_FORMAT_NV12;
    this->disparityFormat = DISP_FORMAT_P012_LA_Y_ONLY;
    this->width = 0;
    this->height = 0;
    this->frameRate = 30;
    this->confidenceOutputEn = true;
    this->processingMode = PROCESSING_MODE_AUTO;
    this->noiseOffsetPri = 0.0f;
    this->noiseOffsetAux = 0.0f;
    this->modelType = 1;
    this->modelSwitchFrameCount = 10;
    this->prevDisparityFactor = 1.0f;
    this->disparityMapPrecision = DISP_MAP_PRECISION_FRAC_6BIT;
    this->refinementLevel = REFINEMENT_LEVEL_REFINED_L1;
    this->occlusionOutputEn = false;
    this->disparityStatsEn = false;
    this->rectificationErrorStatsEn = false;
    this->chromaProcEN = false;
    this->maskLowTextureEn = false;
    this->confidenceThreshold = 210;
    this->disparityThreshold = 64;
    this->noiseScaleAux = 0.0f;
    this->noiseScalePri = 0.0f;
    this->rectificationErrTolerance = 0.29f;
    this->segmentationThreshold = 0.5f;
    this->textureThreshold = 0.167f;
    this->searchDirection = SEARCH_DIRECTION_L2R;
    this->edgePenalty = 0.08f;
    this->initialPenalty = 0.19f;
    this->neighborPenalty = 0.22f;
    this->smoothnessPenalty = 0.41f;
    this->imageSharpnessThreshold = 0.0f;
    this->farAwayDisparityLimit = 0.0f;
    this->disparityEdgeThreshold = 0.43f;
    this->matchingCostMetric = 100;
    this->textureMetric = 100;
    this->edgeAlignMetric = 100;
    this->disparityVarianceMetric = 100;
    this->occlusionMetric = 100;
    this->disparityVarianceTolerance = 0.36f;
    this->occlusionTolerance = 0.5f;
    this->refinementThreshold = 0.75f;
    this->maxDisparityRange = 64;
}

DepthFromStereo_Config::DepthFromStereo_Config( const DepthFromStereo_Config &rhs )
{
    (void) memcpy( this, &rhs, sizeof( rhs ) );
}

DepthFromStereo_Config &DepthFromStereo_Config::operator=( const DepthFromStereo_Config &rhs )
{
    (void) memcpy( this, &rhs, sizeof( rhs ) );
    return *this;
}

QCStatus_e DepthFromStereoConfigIfs::VerifyStaticConfig( DataTree &dt, std::string &errors )
{
    QCStatus_e status = QC_STATUS_OK;

    if ( ( dt.GetImageFormat( "format", QC_IMAGE_FORMAT_NV12 ) != QC_IMAGE_FORMAT_NV12 ) and
         ( dt.GetImageFormat( "format", QC_IMAGE_FORMAT_NV12 ) != QC_IMAGE_FORMAT_NV12_UBWC ) )
    {
        errors += "invalid input image format, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    if ( static_cast<DisparityFormat_e>( dt.Get<uint8_t>(
                 "disparityFormat", DISP_FORMAT_P012_LA_Y_ONLY ) ) >= DISP_FORMAT_MAX )
    {
        errors += "invalid disparity map format, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    if ( dt.Get<uint32_t>( "width", 0 ) == 0 )
    {
        errors += "the width is zero, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    if ( dt.Get<uint32_t>( "height", 0 ) == 0 )
    {
        errors += "the height is zero, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    if ( dt.Get<uint32_t>( "fps", 0 ) == 0 )
    {
        errors += "the frame rate is zero, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    ProcessingMode_e processingMode = static_cast<ProcessingMode_e>(
            dt.Get<uint8_t>( "processingMode", PROCESSING_MODE_AUTO ) );
    if ( processingMode >= PROCESSING_MODE_MAX )
    {
        errors += "processing mode out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t offsetPrimary = dt.Get<float32_t>( "offsetPrimary", 0.0f );
    if ( offsetPrimary < -1.0f or offsetPrimary > 1.0f )
    {
        errors += "Primary offset out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t offsetAux = dt.Get<float32_t>( "offsetAux", 0.0f );
    if ( offsetAux < -1.0f or offsetAux > 1.0f )
    {
        errors += "Aux offset out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint8_t modelType = dt.Get<uint8_t>( "modelType", 1 );
    if ( static_cast<int32_t>( modelType ) < 0 or static_cast<int32_t>( modelType ) > 4 )
    {
        errors += "model type out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t prevDisparityFactor = dt.Get<float32_t>( "prevDisparityFactor", 1.0f );
    if ( prevDisparityFactor < 0.5f or prevDisparityFactor > 2 )
    {
        errors += "previous disparity factor out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    DispMapPrecision_e disparityMapPrecision = static_cast<DispMapPrecision_e>(
            dt.Get<uint8_t>( "disparityMapPrecision", DISP_MAP_PRECISION_FRAC_6BIT ) );
    if ( disparityMapPrecision >= DISP_MAP_PRECISION_MAX )
    {
        errors += "disparity map precision out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    RefinementLevel_e refinementLevel = static_cast<RefinementLevel_e>(
            dt.Get<uint8_t>( "refinementLevel", REFINEMENT_LEVEL_REFINED_L1 ) );
    if ( refinementLevel >= REFINEMENT_LEVEL_MAX )
    {
        errors += "refinement level out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint32_t confidenceThreshold = dt.Get<uint32_t>( "confidenceThreshold", 210 );
    if ( confidenceThreshold < 0 or confidenceThreshold > 255 )
    {
        errors += "confidence threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint32_t disparityThreshold = dt.Get<uint32_t>( "disparityThreshold", 64 );
    if ( disparityThreshold < 0 or disparityThreshold > 255 )
    {
        errors += "disparity threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t scalePrimary = dt.Get<float32_t>( "scalePrimary", 0.0f );
    if ( scalePrimary < -1.0f or scalePrimary > 1.0f )
    {
        errors += "Primary scale out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t scaleAux = dt.Get<float32_t>( "scaleAux", 0.0f );
    if ( scaleAux < -1.0f or scaleAux > 1.0f )
    {
        errors += "Aux scale out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t rectificationErrTolerance = dt.Get<float32_t>( "rectificationErrTolerance", 0.29f );
    if ( rectificationErrTolerance < 0 or rectificationErrTolerance > 1 )
    {
        errors += "rectification error tolerance out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t segmentationThreshold = dt.Get<float32_t>( "segmentationThreshold", 0.5f );
    if ( segmentationThreshold < 0 or segmentationThreshold > 1 )
    {
        errors += "segmentation threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t textureThreshold = dt.Get<float32_t>( "textureThreshold", 0.167f );
    if ( textureThreshold < 0 or textureThreshold > 1 )
    {
        errors += "texture threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    SearchDirection_e searchDirection = static_cast<SearchDirection_e>(
            dt.Get<uint8_t>( "searchDirection", SEARCH_DIRECTION_L2R ) );
    if ( searchDirection >= SEARCH_DIRECTION_MAX )
    {
        errors += "search direction out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t initialPenalty = dt.Get<float32_t>( "initialPenalty", 0.19f );
    if ( initialPenalty < 0.0f or initialPenalty > 1.0f )
    {
        errors += "initial penalty out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t edgePenalty = dt.Get<float32_t>( "edgePenalty", 0.08f );
    if ( edgePenalty < 0.0f or edgePenalty > 1.0f )
    {
        errors += "edge penalty out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t smoothnessPenalty = dt.Get<float32_t>( "smoothnessPenalty", 0.41f );
    if ( smoothnessPenalty < 0.0f or smoothnessPenalty > 1.0f )
    {
        errors += "smoothness penalty out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t neighbourPenalty = dt.Get<float32_t>( "neighbourPenalty", 0.22f );
    if ( neighbourPenalty < 0.0f or neighbourPenalty > 1.0f )
    {
        errors += "neighbour penalty out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t imageSharpnessThreshold = dt.Get<float32_t>( "imageSharpnessThreshold", 0.0f );
    if ( imageSharpnessThreshold < 0 or imageSharpnessThreshold > 1 )
    {
        errors += "image sharpness threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t farAwayDisparityLimit = dt.Get<float32_t>( "farAwayDisparityLimit", 0.0f );
    if ( farAwayDisparityLimit < 0 or farAwayDisparityLimit > 1 )
    {
        errors += "far away disparity limit out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t disparityEdgeThreshold = dt.Get<float32_t>( "disparityEdgeThreshold", 0.43f );
    if ( disparityEdgeThreshold < 0 or disparityEdgeThreshold > 1 )
    {
        errors += "disparity edge threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint32_t matchingCostMetric = dt.Get<uint32_t>( "matchingCostMetric", 100 );
    if ( matchingCostMetric < 0 or matchingCostMetric > 100 )
    {
        errors += "matching cost metric out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint32_t textureMetric = dt.Get<uint32_t>( "textureMetric", 100 );
    if ( textureMetric < 0 or textureMetric > 100 )
    {
        errors += "texture metric out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint32_t edgeAlignMetric = dt.Get<uint32_t>( "edgeAlignMetric", 100 );
    if ( edgeAlignMetric < 0 or edgeAlignMetric > 100 )
    {
        errors += "edge align metric out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint32_t disparityVarianceMetric = dt.Get<uint32_t>( "disparityVarianceMetric", 100 );
    if ( disparityVarianceMetric < 0 or disparityVarianceMetric > 100 )
    {
        errors += "disparity variance metric out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint32_t occlusionMetric = dt.Get<uint32_t>( "occlusionMetric", 100 );
    if ( occlusionMetric < 0 or occlusionMetric > 100 )
    {
        errors += "occlusion metric out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t disparityVarianceTolerance = dt.Get<float32_t>( "disparityVarianceTolerance", 0.36f );
    if ( disparityVarianceTolerance < 0 or disparityVarianceTolerance > 1 )
    {
        errors += "disparity variance tolerance out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t occlusionTolerance = dt.Get<float32_t>( "occlusionTolerance", 0.5f );
    if ( occlusionTolerance < 0 or occlusionTolerance > 1 )
    {
        errors += "occlusion tolerance out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t refinementThreshold = dt.Get<float32_t>( "refinementThreshold", 0.75f );
    if ( refinementThreshold < 0 or refinementThreshold > 1 )
    {
        errors += "refinement threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint32_t maxDisparityRange = dt.Get<uint32_t>( "maxDisparityRange", 64 );
    if ( maxDisparityRange < 16 or maxDisparityRange > 92 )
    {
        errors += "max disparity out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    return status;
}

QCStatus_e DepthFromStereoConfigIfs::ParseStaticConfig( DataTree &dt, std::string &errors )
{
    QCStatus_e status = VerifyStaticConfig( dt, errors );

    if ( QC_STATUS_OK == status )
    {
        m_config.nodeId.name = dt.Get<std::string>( "name", "" );
        m_config.nodeId.id = dt.Get<uint8_t>( "id", UINT8_MAX );

        m_config.imageFormat = dt.GetImageFormat( "format", QC_IMAGE_FORMAT_NV12 );
        m_config.disparityFormat = static_cast<DisparityFormat_e>(
                dt.Get<uint8_t>( "disparityFormat", DISP_FORMAT_P012_LA_Y_ONLY ) );
        m_config.width = dt.Get<uint32_t>( "width", 0 );
        m_config.height = dt.Get<uint32_t>( "height", 0 );
        m_config.frameRate = dt.Get<uint32_t>( "fps", 30 );
        m_config.confidenceOutputEn = dt.Get<bool>( "confidenceOutputEn", true );
        m_config.processingMode = static_cast<ProcessingMode_e>(
                dt.Get<uint8_t>( "processingMode", PROCESSING_MODE_AUTO ) );
        m_config.noiseOffsetPri = dt.Get<float32_t>( "noiseOffsetPrimary", 0.0f );
        m_config.noiseOffsetAux = dt.Get<float32_t>( "noiseOffsetAux", 0.0f );
        m_config.modelType = dt.Get<uint8_t>( "modelType", 1 );
        m_config.modelSwitchFrameCount = dt.Get<uint8_t>( "modelSwitchFrameCount", 10 );
        m_config.prevDisparityFactor = dt.Get<float32_t>( "prevDisparityFactor", 1.0f );
        m_config.disparityMapPrecision = static_cast<DispMapPrecision_e>(
                dt.Get<uint8_t>( "disparityMapPrecision", DISP_MAP_PRECISION_FRAC_6BIT ) );
        m_config.refinementLevel = static_cast<RefinementLevel_e>(
                dt.Get<uint8_t>( "refinementLevel", REFINEMENT_LEVEL_REFINED_L1 ) );
        m_config.occlusionOutputEn = dt.Get<bool>( "occlusionOutputEn", false );
        m_config.disparityStatsEn = dt.Get<bool>( "disparityStatsEn", false );
        m_config.rectificationErrorStatsEn = dt.Get<bool>( "rectificationErrorStatsEn", false );
        m_config.chromaProcEN = dt.Get<bool>( "chromaProcEN", false );
        m_config.maskLowTextureEn = dt.Get<bool>( "maskLowTextureEn", false );
        m_config.confidenceThreshold = dt.Get<uint32_t>( "confidenceThreshold", 210 );
        m_config.disparityThreshold = dt.Get<uint32_t>( "disparityThreshold", 64 );
        m_config.noiseScalePri = dt.Get<float32_t>( "noiseScalePrimary", 0.0f );
        m_config.noiseScaleAux = dt.Get<float32_t>( "noiseScaleAux", 0.0f );
        m_config.rectificationErrTolerance =
                dt.Get<float32_t>( "rectificationErrTolerance", 0.29f );
        m_config.segmentationThreshold = dt.Get<float32_t>( "segmentationThreshold", 0.5f );
        m_config.textureThreshold = dt.Get<float32_t>( "textureThreshold", 0.167f );
        m_config.searchDirection = static_cast<SearchDirection_e>(
                dt.Get<uint8_t>( "searchDirection", SEARCH_DIRECTION_L2R ) );
        m_config.initialPenalty = dt.Get<float32_t>( "initialPenalty", 0.19f );
        m_config.edgePenalty = dt.Get<float32_t>( "edgePenalty", 0.08f );
        m_config.smoothnessPenalty = dt.Get<float32_t>( "smoothnessPenalty", 0.41f );
        m_config.neighborPenalty = dt.Get<float32_t>( "neighbourPenalty", 0.22f );
        m_config.imageSharpnessThreshold = dt.Get<float32_t>( "imageSharpnessThreshold", 0.29f );
        m_config.farAwayDisparityLimit = dt.Get<float32_t>( "farAwayDisparityLimit", 0.0f );
        m_config.disparityEdgeThreshold = dt.Get<float32_t>( "disparityEdgeThreshold", 0.43f );
        m_config.matchingCostMetric = dt.Get<uint32_t>( "matchingCostMetric", 100 );
        m_config.textureMetric = dt.Get<uint32_t>( "textureMetric", 100 );
        m_config.edgeAlignMetric = dt.Get<uint32_t>( "edgeAlignMetric", 100 );
        m_config.disparityVarianceMetric = dt.Get<uint32_t>( "disparityVarianceMetric", 100 );
        m_config.occlusionMetric = dt.Get<uint32_t>( "occlusionMetric", 100 );
        m_config.disparityVarianceTolerance =
                dt.Get<float32_t>( "disparityVarianceTolerance", 0.36f );
        m_config.occlusionTolerance = dt.Get<float32_t>( "occlusionTolerance", 0.5f );
        m_config.refinementThreshold = dt.Get<float32_t>( "refinementThreshold", 0.75f );
        m_config.maxDisparityRange = dt.Get<uint32_t>( "maxDisparityRange", 64 );

        m_config.executeMode = QC_EXECUTE_MODE_SYNC;
        m_config.processor = QC_PROCESSOR_MAX;
        m_config.coreIds.clear();
        Memory::ImageBasicProps_t basicProps( m_config.width, m_config.height,
                                              m_config.imageFormat );
        Memory::UtilsBase memoryUtils;
        Memory::ImageProps_t inputProps;
        status = memoryUtils.SetImagePropsFromImageBasicProp( basicProps, inputProps );
        if ( QC_STATUS_OK != status )
        {
            errors += "failed to derive stereo input buffer properties, ";
            return status;
        }
        m_config.inputs = {
                { "primaryImage", QC_BUFFER_TYPE_IMAGE, inputProps },
                { "auxiliaryImage", QC_BUFFER_TYPE_IMAGE, inputProps },
        };
        const uint32_t disparityHeight = ( ( m_config.height + 1U ) / 2U ) * 2U;
        const uint32_t disparityWidth = ( ( m_config.width + 127U ) / 128U ) * 128U;
        m_config.outputs = {
                { "disparityMap", QC_BUFFER_TYPE_TENSOR,
                  Memory::TensorProps_t( QC_TENSOR_TYPE_UINT_16,
                                         { 1U, disparityHeight, disparityWidth, 1U },
                                         QC_MEMORY_ALLOCATOR_DMA_EVA ) },
        };
        if ( m_config.confidenceOutputEn )
        {
            m_config.outputs.push_back(
                    { "disparityConfidence", QC_BUFFER_TYPE_TENSOR,
                      Memory::TensorProps_t( QC_TENSOR_TYPE_UINT_8,
                                             { 1U, disparityHeight, disparityWidth, 1U },
                                             QC_MEMORY_ALLOCATOR_DMA_EVA ) } );
        }
    }

    return status;
}

QCStatus_e DepthFromStereoConfigIfs::ApplyDynamicConfig( DataTree &dt, std::string &errors )
{
    // TBD in phase 2
    QCStatus_e status = QC_STATUS_OK;
    return status;
}

QCStatus_e DepthFromStereoConfigIfs::VerifyAndSet( const std::string config, std::string &errors )
{
    QCStatus_e status = NodeConfigBase::VerifyAndSet( config, errors );

    if ( QC_STATUS_OK == status )
    {
        DataTree dt;
        status = m_dataTree.Get( "static", dt );
        if ( QC_STATUS_OK == status )
        {
            status = ParseStaticConfig( dt, errors );
        }
        else
        {
            status = m_dataTree.Get( "dynamic", dt );
            if ( QC_STATUS_OK == status )
            {
                status = ApplyDynamicConfig( dt, errors );
            }
        }
    }

    return status;
}

// Parses a schema literal into a DataTree, logging and resetting to empty
// on failure so callers never see partial data. File-local (not a
// DepthFromStereoConfigIfs member) since it is only ever used by
// GetOptions() below to parse the file-scope schema literals.
static QCStatus_e LoadJson( const std::string &json, DataTree &dt )
{
    std::string errors;
    QCStatus_e status = dt.Load( json, errors );
    if ( QC_STATUS_OK != status )
    {
        QC_LOG_ERROR( "DepthFromStereoConfigIfs::LoadJson failed (status=%d): %s", status,
                      errors.c_str() );
        dt = DataTree();
    }
    return status;
}

// Serializes one QCBufferDescriptorInfo_t into the buffer-descriptor shape
// used by buffers.inputs/outputs. DepthFromStereo has both image inputs
// (primaryImage/auxiliaryImage) and tensor outputs (disparityMap/
// disparityConfidence), so both variants are handled here.
static DataTree ConvertBufferDescriptorInfoToJson( const QCBufferDescriptorInfo_t &info )
{
    DataTree entry;

    entry.Set<std::string>( "name", info.name );

    const Memory::ImageProps_t *pImageProps = std::get_if<Memory::ImageProps_t>( &info.bufProps );
    const Memory::TensorProps_t *pTensorProps =
            std::get_if<Memory::TensorProps_t>( &info.bufProps );

    if ( nullptr != pImageProps )
    {
        entry.Set<std::string>( "bufferType", "image" );
        entry.SetImageFormat( "imageProps.format", pImageProps->format );
        entry.Set<uint32_t>( "imageProps.width", pImageProps->width );
        entry.Set<uint32_t>( "imageProps.height", pImageProps->height );

        const uint32_t numPlanes = pImageProps->numPlanes;
        std::vector<uint32_t> stride( pImageProps->stride, pImageProps->stride + numPlanes );
        std::vector<uint32_t> actualHeight( pImageProps->actualHeight,
                                            pImageProps->actualHeight + numPlanes );
        std::vector<uint32_t> planeBufSize( pImageProps->planeBufSize,
                                            pImageProps->planeBufSize + numPlanes );
        entry.Set<uint32_t>( "imageProps.numPlanes", numPlanes );
        entry.Set<uint32_t>( "imageProps.stride", stride );
        entry.Set<uint32_t>( "imageProps.actualHeight", actualHeight );
        entry.Set<uint32_t>( "imageProps.planeBufSize", planeBufSize );
    }
    else if ( nullptr != pTensorProps )
    {
        entry.Set<std::string>( "bufferType", "tensor" );
        entry.SetTensorType( "tensorProps.tensorType", pTensorProps->tensorType );
        std::vector<uint32_t> dims( pTensorProps->dims,
                                    pTensorProps->dims + pTensorProps->numDims );
        entry.Set<uint32_t>( "tensorProps.dims", dims );
        entry.Set<uint32_t>( "tensorProps.numDims", pTensorProps->numDims );
    }

    return entry;
}

// Build the node's {name, id} mapping from logical buffer name to
// globalBufferId. There is no JSON key to override these IDs —
// DepthFromStereoBufferMapping_t's
// defaults (primaryImage=0, auxiliaryImage=1, disparityMap=2,
// disparityConfidence=3) are the only IDs ProcessFrameDescriptor ever
// looks up against, so they are read directly from bufferMap rather than
// reinvented as a sequential counter here. disparityConfidence is only
// included when confidenceOutputEn actually added that output buffer.
static std::vector<DataTree> BuildBufferIdMap( const DepthFromStereo_Config_t &config )
{
    std::vector<DataTree> result;
    const DepthFromStereoBufferMapping_t &bufferMap = config.bufferMap;

    DataTree primary;
    primary.Set<std::string>( "name", "primaryImage" );
    primary.Set<uint32_t>( "id", bufferMap.primaryImageBufferId );
    result.push_back( primary );

    DataTree aux;
    aux.Set<std::string>( "name", "auxiliaryImage" );
    aux.Set<uint32_t>( "id", bufferMap.auxilaryImageBufferId );
    result.push_back( aux );

    DataTree disparityMap;
    disparityMap.Set<std::string>( "name", "disparityMap" );
    disparityMap.Set<uint32_t>( "id", bufferMap.disparityMapBufferId );
    result.push_back( disparityMap );

    if ( config.confidenceOutputEn )
    {
        DataTree disparityConfidence;
        disparityConfidence.Set<std::string>( "name", "disparityConfidence" );
        disparityConfidence.Set<uint32_t>( "id", bufferMap.disparityConfidenceMapBufferId );
        result.push_back( disparityConfidence );
    }

    return result;
}

QCStatus_e DepthFromStereoConfigIfs::GetOptions( std::string &options )
{
    QCStatus_e status = QC_STATUS_OK;

    // First call: parse the file-scope schema literals into m_optionsTree
    // and serialise. Gated by m_bSchemaLoaded so subsequent calls skip the
    // (relatively expensive) JSON parsing. If any LoadJson fails — which
    // would indicate a malformed schema literal — log and return the
    // (empty) m_options; the flag stays false so a future call can retry.
    if ( false == m_bSchemaLoaded )
    {
        DataTree staticSchema;
        DataTree schemaVersion;
        DataTree configWrapper;
        QCStatus_e loadStatus = QC_STATUS_OK;

        loadStatus = LoadJson( DFS_STATIC_CONFIG_SCHEMA, staticSchema );
        if ( QC_STATUS_OK == loadStatus )
        {
            loadStatus = LoadJson( DFS_SCHEMA_VERSION, schemaVersion );
        }
        if ( QC_STATUS_OK == loadStatus )
        {
            loadStatus = LoadJson( DFS_CONFIG_WRAPPER, configWrapper );
        }

        if ( QC_STATUS_OK != loadStatus )
        {
            QC_ERROR( "DepthFromStereoConfigIfs: failed to parse one of the file-scope schema "
                      "literals; m_options remains empty." );
            status = loadStatus;
        }
        else
        {
            // configWrapper is self-contained: carries its own $defs so the
            // user can copy `config` and paste into JEdison standalone.
            // Composed as one flat subtree (checked via LoadJson's status
            // above) rather than many individual dotted-path Set() calls.
            configWrapper.Set( "$defs.staticConfig", staticSchema );
            configWrapper.Set( "$defs.schemaVersion", schemaVersion );

            m_optionsTree.Set<uint32_t>( "version", QCNODE_DFS_VERSION );
            m_optionsTree.Set( "config", configWrapper );

            // buffers / bufferIdMap — empty placeholders until the block
            // below (populated unconditionally since DepthFromStereo has
            // no externally-loaded model; buffer info is cheap to derive
            // from the already-parsed static config).
            std::vector<DataTree> emptyArr;
            m_optionsTree.Set( "buffers.inputs", emptyArr );
            m_optionsTree.Set( "buffers.outputs", emptyArr );
            m_optionsTree.Set( "bufferIdMap", emptyArr );

            m_options = m_optionsTree.Dump();
            m_bSchemaLoaded = true;
        }
    }

    // DepthFromStereo has no externally-loaded model, and m_config is a
    // plain member (not behind a pointer that could be null), so buffers/
    // bufferIdMap are simply recomputed fresh from m_config.inputs/outputs
    // on every call rather than cached. Before a
    // successful VerifyAndSet(), m_config.inputs/outputs are empty (their
    // default QCNodeConfigBase_t state), so this naturally yields empty
    // buffers/bufferIdMap without needing a null-pointer guard.
    if ( true == m_bSchemaLoaded )
    {
        std::vector<DataTree> inputBufs;
        std::vector<DataTree> outputBufs;
        for ( auto &info : m_config.inputs )
        {
            inputBufs.push_back( ConvertBufferDescriptorInfoToJson( info ) );
        }
        for ( auto &info : m_config.outputs )
        {
            outputBufs.push_back( ConvertBufferDescriptorInfoToJson( info ) );
        }
        m_optionsTree.Set( "buffers.inputs", inputBufs );
        m_optionsTree.Set( "buffers.outputs", outputBufs );

        if ( false == m_config.outputs.empty() )
        {
            std::vector<DataTree> globalMap = BuildBufferIdMap( m_config );
            m_optionsTree.Set( "bufferIdMap", globalMap );
        }
        else
        {
            // Explicitly clear rather than leave untouched: BuildBufferIdMap()
            // derives its entries from m_config.bufferMap/confidenceOutputEn,
            // not from m_config.outputs, so it would happily return a non-empty
            // map even when outputs is empty (pre-VerifyAndSet(), or after
            // Reset() clears outputs post-DeInitialize()) — without this branch
            // m_optionsTree's bufferIdMap would keep whatever it was set to on
            // the last call that did have outputs, i.e. go stale.
            std::vector<DataTree> emptyMap;
            m_optionsTree.Set( "bufferIdMap", emptyMap );
        }

        m_options = m_optionsTree.Dump();
    }

    options = m_options;
    return status;
}

void DepthFromStereoConfigIfs::Reset()
{
    m_config.inputs.clear();
    m_config.outputs.clear();
}


PixelFormat DepthFromStereo::GetInputImageFormat( QCImageFormat_e imageFormat )
{
    PixelFormat format = PixelFormat::NV12;

    switch ( imageFormat )
    {
        case QC_IMAGE_FORMAT_NV12:
        {
            format = PixelFormat::NV12;
            break;
        }
        case QC_IMAGE_FORMAT_NV12_UBWC:
        {
            format = PixelFormat::NV12_UBWC;
            break;
        }
        default:
        {
            QC_ERROR( "DepthFromStereo: Unsupport color format: %d. Setting defalut color format",
                      imageFormat );
            break;
        }
    }

    return format;
}

PixelFormat DepthFromStereo::GetDisparityMapFormat( DisparityFormat_e disparityFormat )
{
    PixelFormat format = PixelFormat::P012_LA_Y_ONLY;

    switch ( disparityFormat )
    {
        case DISP_FORMAT_P012_LA_Y_ONLY:
        {
            format = PixelFormat::P012_LA_Y_ONLY;
            break;
        }
        default:
        {
            QC_ERROR( "DepthFromStereo: Unsupport color format: %d. Setting default color format",
                      disparityFormat );
            break;
        }
    }

    return format;
}

QCStatus_e DepthFromStereo::UpdateIconfig( StereoDisparity::ConfigMap &configMap,
                                           const DepthFromStereo_Config_t &configuration )
{
    QCStatus_e ret = QC_STATUS_OK;
    ConfigMapStatus status = ConfigMapStatus::SUCCESS;

    status = configMap.Set( StereoDisparity::ConfigId::AVERAGE_FPS,
                            static_cast<uint32_t>( configuration.frameRate ) );
    if ( status != ConfigMapStatus::SUCCESS )
    {
        QC_ERROR( "DepthFromStereo: Failed to set AVERAGE_FPS: %d", status );
        ret = QC_STATUS_FAIL;
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( StereoDisparity::ConfigId::PRIMARY_IMAGE_INFO, &m_imageInfo );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set PRIMARY_IMAGE_INFO: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( StereoDisparity::ConfigId::AUXILIARY_IMAGE_INFO, &m_imageInfo );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set AUXILIARY_IMAGE_INFO: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( StereoDisparity::ConfigId::CONFIDENCE_OUTPUT_EN,
                                configuration.confidenceOutputEn );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set CONFIDENCE_OUTPUT_EN: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( StereoDisparity::ConfigId::OCCLUSION_OUTPUT_EN,
                                configuration.occlusionOutputEn );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set OCCLUSION_OUTPUT_EN: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( StereoDisparity::ConfigId::DISPARITY_STATS_EN,
                                configuration.disparityStatsEn );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set DISPARITY_STATS_EN: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( StereoDisparity::ConfigId::RECTIFICATION_ERROR_STATS_EN,
                                configuration.rectificationErrorStatsEn );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set RECTIFICATION_ERROR_STATS_EN: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( StereoDisparity::ConfigId::DISPARITY_MAP_FORMAT,
                                GetDisparityMapFormat( configuration.disparityFormat ) );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set DISPARITY_MAP_FORMAT: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( configuration.processingMode == PROCESSING_MODE_AUTO )
        {
            status = configMap.Set( StereoDisparity::ConfigId::MODE, StereoDisparity::Mode::AUTO );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set MODE: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else if ( configuration.processingMode == PROCESSING_MODE_DL )
        {
            status = configMap.Set( StereoDisparity::ConfigId::MODE, StereoDisparity::Mode::DL );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set MODE: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else
        {
            status = configMap.Set( StereoDisparity::ConfigId::MODE, StereoDisparity::Mode::SGM );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set MODE: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }

    return ret;
}


QCStatus_e DepthFromStereo::ValidateImageDesc( const ImageDescriptor_t &imgDesc,
                                               const DepthFromStereo_Config_t &config )
{
    QCStatus_e ret = QC_STATUS_OK;
    if ( ( imgDesc.type != QC_BUFFER_TYPE_IMAGE ) or ( imgDesc.GetDataPtr() == nullptr ) or
         ( config.imageFormat != imgDesc.format ) or ( config.width != imgDesc.width ) or
         ( config.height != imgDesc.height ) or m_imageInfo.nPlanes != imgDesc.numPlanes )
    {
        QC_ERROR( "imgDesc descriptor is invalid!" );
        ret = QC_STATUS_INVALID_BUF;
    }
    else
    {
        for ( uint32_t i = 0; i < m_imageInfo.nPlanes; i++ )
        {
            if ( m_imageInfo.nWidthStride[i] != imgDesc.stride[i] )
            {
                QC_ERROR( "imgDesc with invalid stride in plane %u: %u != %u", i,
                          m_imageInfo.nWidthStride[i], imgDesc.stride[i] );
                ret = QC_STATUS_INVALID_BUF;
            }
            else if ( m_imageInfo.nAlignedSize[i] != imgDesc.planeBufSize[i] )
            {
                QC_ERROR( "imgDesc with invalid plane buf size in plane %u: %u != %u", i,
                          m_imageInfo.nAlignedSize[i], imgDesc.planeBufSize[i] );
                ret = QC_STATUS_INVALID_BUF;
            }
            else
            {
                /* OK */
            }
        }
    }

    return ret;
}


QCStatus_e DepthFromStereo::SetInitialFrameConfig( StereoDisparity::ConfigMap &configMapFrame,
                                                   const DepthFromStereo_Config_t &configuration )
{
    QCStatus_e ret = QC_STATUS_OK;
    ConfigMapStatus status = ConfigMapStatus::SUCCESS;

    noiseToleranceOffset.nOffsetPri = configuration.noiseOffsetPri;
    noiseToleranceOffset.nOffsetAux = configuration.noiseOffsetAux;
    noiseToleranceScale.nScalePri = configuration.noiseScalePri;
    noiseToleranceScale.nScaleAux = configuration.noiseScaleAux;
    penalties.nInitialPenalty = configuration.initialPenalty;
    penalties.nEdgePenalty = configuration.edgePenalty;
    penalties.nSmoothnessPenalty = configuration.smoothnessPenalty;
    penalties.nNeighborPenalty = configuration.neighborPenalty;

    status = configMapFrame.Set( StereoDisparity::ConfigId::MAX_DISPARITY_RANGE,
                                 configuration.maxDisparityRange );
    if ( status != ConfigMapStatus::SUCCESS )
    {
        QC_ERROR( "DepthFromStereo: Failed to set MAX_DISPARITY_RANGE: %d", status );
        ret = QC_STATUS_FAIL;
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( configuration.disparityMapPrecision == DISP_MAP_PRECISION_FRAC_6BIT )
        {
            status = configMapFrame.Set( StereoDisparity::ConfigId::DISPARITY_MAP_PRECISION,
                                         StereoDisparity::Precision::FRAC_6BIT );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set DISPARITY_MAP_PRECISION: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else if ( configuration.disparityMapPrecision == DISP_MAP_PRECISION_FRAC_4BIT )
        {
            status = configMapFrame.Set( StereoDisparity::ConfigId::DISPARITY_MAP_PRECISION,
                                         StereoDisparity::Precision::FRAC_4BIT );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set DISPARITY_MAP_PRECISION: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else
        {
            status = configMapFrame.Set( StereoDisparity::ConfigId::DISPARITY_MAP_PRECISION,
                                         StereoDisparity::Precision::INT );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set DISPARITY_MAP_PRECISION: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( configuration.refinementLevel == REFINEMENT_LEVEL_NONE )
        {
            status = configMapFrame.Set( StereoDisparity::ConfigId::REFINEMENT_LEVEL,
                                         StereoDisparity::RefinementLevel::NONE );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set REFINEMENT_LEVEL: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else if ( configuration.refinementLevel == REFINEMENT_LEVEL_REFINED_L1 )
        {
            status = configMapFrame.Set( StereoDisparity::ConfigId::REFINEMENT_LEVEL,
                                         StereoDisparity::RefinementLevel::REFINED_L1 );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set REFINEMENT_LEVEL: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else
        {
            status = configMapFrame.Set( StereoDisparity::ConfigId::REFINEMENT_LEVEL,
                                         StereoDisparity::RefinementLevel::REFINED_L2 );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set REFINEMENT_LEVEL: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::CHROMA_PROC_EN,
                                     configuration.chromaProcEN );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set CHROMA_PROC_EN: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::NOISE_TOLERANCE_SCALE,
                                     &noiseToleranceScale );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set NOISE_TOLERANCE_SCALE: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::NOISE_TOLERANCE_OFFSET,
                                     &noiseToleranceOffset );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set NOISE_TOLERANCE_OFFSET: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::DISPARITY_VARIANCE_TOLERANCE,
                                     configuration.disparityVarianceTolerance );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set DISPARITY_VARIANCE_TOLERANCE: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::OCCLUSION_TOLERANCE,
                                     configuration.occlusionTolerance );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set OCCLUSION_TOLERANCE: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::PENALTIES, &penalties );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set PENALTIES: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::MATCHING_COST_METRIC,
                                     configuration.matchingCostMetric );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set MATCHING_COST_METRIC: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::TEXTURE_METRIC,
                                     configuration.textureMetric );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set TEXTURE_METRIC: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::EDGE_ALIGN_METRIC,
                                     configuration.edgeAlignMetric );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set EDGE_ALIGN_METRIC: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::DISPARITY_VARIANCE_METRIC,
                                     configuration.disparityVarianceMetric );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set DISPARITY_VARIANCE_METRIC: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::OCCLUSION_METRIC,
                                     configuration.occlusionMetric );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set OCCLUSION_METRIC: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::SEGMENTATION_THRESHOLD,
                                     configuration.segmentationThreshold );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set SEGMENTATION_THRESHOLD: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::IMAGE_SHARPNESS_THRESHOLD,
                                     configuration.imageSharpnessThreshold );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set IMAGE_SHARPNESS_THRESHOLD: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::DISPARITY_EDGE_THRESHOLD,
                                     configuration.disparityEdgeThreshold );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set DISPARITY_EDGE_THRESHOLD: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::REFINEMENT_THRESHOLD,
                                     configuration.refinementThreshold );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set REFINEMENT_THRESHOLD: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::TEXTURE_THRESHOLD,
                                     configuration.textureThreshold );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set TEXTURE_THRESHOLD: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::MASK_LOW_TEXTURE_EN,
                                     configuration.maskLowTextureEn );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set MASK_LOW_TEXTURE_EN: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::RECTIFICATION_ERR_TOLERANCE,
                                     configuration.rectificationErrTolerance );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set RECTIFICATION_ERR_TOLERANCE: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( configuration.searchDirection == SEARCH_DIRECTION_L2R )
        {
            status = configMapFrame.Set( StereoDisparity::ConfigId::SEARCH_DIRECTION,
                                         StereoDisparity::SearchDir::L2R );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set SEARCH_DIRECTION: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else
        {
            status = configMapFrame.Set( StereoDisparity::ConfigId::SEARCH_DIRECTION,
                                         StereoDisparity::SearchDir::R2L );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: Failed to set SEARCH_DIRECTION: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( StereoDisparity::ConfigId::FAR_AWAY_DISPARITY_LIMIT,
                                     configuration.farAwayDisparityLimit );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to set FAR_AWAY_DISPARITY_LIMIT: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    return ret;
}

QCStatus_e DepthFromStereo::RegisterMemory( const BufferDescriptor_t &bufferDesc, Buffer &pBuff )
{
    QCStatus_e ret = QC_STATUS_OK;
    Status eStatus = Status::EFAIL;
    Buffer buff;

    if ( bufferDesc.pBuf == nullptr )
    {
        QC_ERROR( "DepthFromStereo: Buffer data ptr is nullptr" );
        ret = QC_STATUS_INVALID_BUF;
    }
    else
    {
        const std::lock_guard<std::mutex> lock( m_memMapMutex );
        Buffer *pFound = nullptr;

        ret = m_memMap.Find( bufferDesc.GetDataPtr(), pFound );
        if ( QC_STATUS_OK == ret )
        {
            pBuff = *pFound;
        }
        else
        {
            ret = QC_STATUS_OK;
            QC_DEBUG( "DepthFromStereo: Buffer not found in map" );
            QC_DEBUG( "DepthFromStereo: Buffer size %d", bufferDesc.GetDataSize() );
            QC_DEBUG( "DepthFromStereo: Buffer offset %d", bufferDesc.offset );
            QC_DEBUG( "DepthFromStereo: Buffer dmahandle %lu", bufferDesc.dmaHandle );

            buff.nSize = static_cast<uint32_t>( bufferDesc.GetDataSize() );
            buff.nOffset = static_cast<uint32_t>( bufferDesc.offset );
            buff.pAddress = bufferDesc.pBuf;
            buff.hHandle = (BufferHandle) bufferDesc.dmaHandle;

            eStatus = BufferRegister( m_session, buff );
            if ( eStatus != Status::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: DFS memory register(%p) failed: %d",
                          bufferDesc.GetDataPtr(), eStatus );
                ret = QC_STATUS_FAIL;
            }
            else
            {
                ret = m_memMap.Insert( bufferDesc.GetDataPtr(), buff );
                if ( QC_STATUS_OK != ret )
                {
                    QC_ERROR( "DepthFromStereo: memory map insert failed (%u max entries): %d",
                              QC_NODE_DFS_MAX_BUFFERS, ret );
                }
                else
                {
                    pBuff = buff;
                }
            }
        }
    }
    return ret;
}


QCStatus_e DepthFromStereo::Initialize( QCNodeInit_t &config )
{
    QCStatus_e ret = QC_STATUS_OK;

    std::string errors;
    Status eStatus = Status::SUCCESS;
    PixelFormat format;
    const DepthFromStereo_Config_t &configuration =
            dynamic_cast<const DepthFromStereo_Config_t &>( GetConfigurationIfs().Get() );

    ret = GetConfigurationIfs().VerifyAndSet( config.config, errors );

    if ( ret == QC_STATUS_OK )
    {
        ret = NodeBase::Init( GetConfigurationIfs().Get().nodeId );
    }
    else
    {
        QC_ERROR( "DepthFromStereo: config error: %s", errors.c_str() );
    }

    if ( ret == QC_STATUS_OK )
    {
        std::string sessionName{ "DEPTH_FROM_STEREO" };
        sessionConfigMap.Set( Session::ConfigId::NAME, &sessionName );
        sessionConfigMap.Set( Session::ConfigId::TYPE, Session::Type::CV );
        sessionConfigMap.Set( Session::ConfigId::PRIORITY, Session::Priority::REALTIME_MED );

        format = GetInputImageFormat( configuration.imageFormat );

        eStatus = ImageInfoQuery( format, configuration.width, configuration.height, m_imageInfo );
        if ( eStatus != Status::SUCCESS )
        {
            QC_ERROR( "DepthFromStereo: Failed to get image info: %d", eStatus );
            ret = QC_STATUS_FAIL;
        }
        else
        {
            QC_DEBUG( "DepthFromStereo: Successfully retreived image info" );
        }
    }
    else
    {
        QC_ERROR( "DepthFromStereo: Failure to initialize node" );
    }

    if ( ret == QC_STATUS_OK )
    {
        m_session = Session::Create( sessionConfigMap, nullptr, nullptr );
        if ( m_session == nullptr )
        {
            QC_ERROR( "DepthFromStereo: Failed to create session" );
            ret = QC_STATUS_FAIL;
        }
        else
        {
            QC_DEBUG( "DepthFromStereo: Successfully created session %d", ret );
        }
    }

    if ( ret == QC_STATUS_OK )
    {
        ret = UpdateIconfig( configMap, configuration );
        if ( ret == QC_STATUS_OK )
        {
            m_state = QC_OBJECT_STATE_READY;
        }
        else
        {
            QC_ERROR( "DepthFromStereo: UpdateIconfig failed" );
        }
    }


    if ( ret == QC_STATUS_OK )
    {
        m_stereoDisparity = StereoDisparity::Create( m_session, configMap );
        if ( m_stereoDisparity == nullptr )
        {
            ret = QC_STATUS_FAIL;
            QC_ERROR( "DepthFromStereo: Stereo disparity creation failed %d", ret );
            Status status = m_session->Destroy();
            if ( status != Status::SUCCESS )
            {
                ret = QC_STATUS_FAIL;
                QC_ERROR( "DepthFromStereo: Session destroy failed %d", ret );
            }
            m_session = nullptr;
        }
    }

    return ret;
}


QCStatus_e DepthFromStereo::Start()
{
    QCStatus_e ret = QC_STATUS_OK;
    Status status = Status::SUCCESS;
    const DepthFromStereo_Config_t &configuration =
            dynamic_cast<const DepthFromStereo_Config_t &>( GetConfigurationIfs().Get() );

    if ( m_state != QC_OBJECT_STATE_READY )
    {
        QC_ERROR( "DepthFromStereo: Start is not allowed when in state %d!", m_state );
        ret = QC_STATUS_BAD_STATE;
    }
    else
    {
        status = m_session->Start();
        if ( status != Status::SUCCESS )
        {
            ret = QC_STATUS_FAIL;
            QC_ERROR( "DepthFromStereo: Session start failed %d", ret );
        }
        if ( ret == QC_STATUS_OK )
        {
            ret = SetInitialFrameConfig( configMap, configuration );
            if ( ret == QC_STATUS_OK )
            {
                m_state = QC_OBJECT_STATE_RUNNING;
            }
            else
            {
                QC_ERROR( "DepthFromStereo: SetInitialFrameConfig failed" );
            }
        }
    }

    return ret;
}


QCStatus_e DepthFromStereo::ProcessFrameDescriptor( QCFrameDescriptorNodeIfs &frameDesc )
{
    QCStatus_e ret = QC_STATUS_OK;
    Status status = Status::EFAIL;
    Buffer priMem;
    Buffer auxMem;
    Buffer dispMem;
    Buffer confMem;
    StereoDisparity::Output sOutput;
    StereoDisparity::Input sInput;

    if ( m_state != QC_OBJECT_STATE_RUNNING )
    {
        QC_ERROR( "DepthFromStereo: Execute is not allowed when in state %d!", m_state );
        ret = QC_STATUS_BAD_STATE;
    }
    else
    {
        const DepthFromStereo_Config_t &configuration =
                dynamic_cast<const DepthFromStereo_Config_t &>( GetConfigurationIfs().Get() );
        const DepthFromStereoBufferMapping_t &bufferMap = configuration.bufferMap;
        const ImageDescriptor_t *pPriImgDesc = dynamic_cast<const ImageDescriptor_t *>(
                &frameDesc.GetBuffer( bufferMap.primaryImageBufferId ) );
        const ImageDescriptor_t *pAuxImgDesc = dynamic_cast<const ImageDescriptor_t *>(
                &frameDesc.GetBuffer( bufferMap.auxilaryImageBufferId ) );
        const TensorDescriptor_t *pDispMapDesc = dynamic_cast<const TensorDescriptor_t *>(
                &frameDesc.GetBuffer( bufferMap.disparityMapBufferId ) );

        if ( pPriImgDesc == nullptr )
        {
            QC_ERROR( "invalid primary image buffer (id %u)", bufferMap.primaryImageBufferId );
            ret = QC_STATUS_FAIL;
        }

        if ( pAuxImgDesc == nullptr )
        {
            QC_ERROR( "invalid aux image buffer (id %u)", bufferMap.auxilaryImageBufferId );
            ret = QC_STATUS_FAIL;
        }

        if ( pDispMapDesc == nullptr )
        {
            QC_ERROR( "invalid disparity tensor buffer (id %u)", bufferMap.disparityMapBufferId );
            ret = QC_STATUS_FAIL;
        }

        if ( ret == QC_STATUS_OK )
        {
            ret = ValidateImageDesc( *pPriImgDesc, configuration );
        }

        if ( ret == QC_STATUS_OK )
        {
            ret = ValidateImageDesc( *pAuxImgDesc, configuration );
        }

        if ( ret == QC_STATUS_OK )
        {
            ret = RegisterMemory( *pPriImgDesc, priMem );
        }

        if ( ret == QC_STATUS_OK )
        {
            ret = RegisterMemory( *pAuxImgDesc, auxMem );
        }

        if ( ret == QC_STATUS_OK )
        {
            ret = RegisterMemory( *pDispMapDesc, dispMem );
        }

        if ( ret == QC_STATUS_OK )
        {
            if ( configuration.confidenceOutputEn == true )
            {
                const TensorDescriptor_t *pDispConfDesc = dynamic_cast<const TensorDescriptor_t *>(
                        &frameDesc.GetBuffer( bufferMap.disparityConfidenceMapBufferId ) );
                if ( pDispConfDesc == nullptr )
                {
                    QC_ERROR( "invalid confidence tensor buffer (id %u)",
                              bufferMap.disparityConfidenceMapBufferId );
                    ret = QC_STATUS_FAIL;
                }
                if ( ret == QC_STATUS_OK )
                {
                    ret = RegisterMemory( *pDispConfDesc, confMem );
                }
                if ( ret == QC_STATUS_OK )
                {
                    sOutput.sConfMap.sBuffer = confMem;
                }
            }
        }

        if ( ret == QC_STATUS_OK )
        {
            sInput.sPriImage.sImageInfo = m_imageInfo;
            sInput.sAuxImage.sImageInfo = m_imageInfo;
            sInput.sPriImage.sBuffer = priMem;
            sInput.sAuxImage.sBuffer = auxMem;

            sOutput.sDisparityMap.sBuffer = dispMem;

            status = m_stereoDisparity->SubmitSync( sInput, sOutput, configMap );
            if ( status != Status::SUCCESS )
            {
                QC_ERROR( "DepthFromStereo: DFS_Sync failed: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }
    return ret;
}


QCStatus_e DepthFromStereo::Stop()
{
    QCStatus_e ret = QC_STATUS_OK;
    Status status = Status::SUCCESS;

    if ( m_state != QC_OBJECT_STATE_RUNNING )
    {
        QC_ERROR( "DepthFromStereo: Stop is not allowed when in state %d!", m_state );
        ret = QC_STATUS_BAD_STATE;
    }
    else
    {
        status = m_session->Stop();
        if ( status != Status::SUCCESS )
        {
            ret = QC_STATUS_FAIL;
            QC_ERROR( "DepthFromStereo: Failed to stop Session: %d", ret );
        }

        if ( ret == QC_STATUS_OK )
        {
            m_state = QC_OBJECT_STATE_READY;
        }
    }

    return ret;
}


QCStatus_e DepthFromStereo::DeInitialize()
{
    QCStatus_e ret = QC_STATUS_OK;
    Status status = Status::SUCCESS;

    if ( m_state != QC_OBJECT_STATE_READY )
    {
        QC_ERROR( "DepthFromStereo: Deinitialize is not allowed when in state %d!", m_state );
        ret = QC_STATUS_BAD_STATE;
    }
    else
    {
        status = m_stereoDisparity->Destroy();
        if ( status != Status::SUCCESS )
        {
            ret = QC_STATUS_FAIL;
            QC_ERROR( "DepthFromStereo: Failed to destroy stereo disparity: %d", ret );
        }

        {
            const std::lock_guard<std::mutex> lock( m_memMapMutex );

            for ( auto &entry : m_memMap )
            {
                status = BufferDeregister( m_session, entry.second );
                if ( status != Status::SUCCESS )
                {
                    QC_ERROR( "DepthFromStereo: Mem Deregister(%p) failed: %d",
                              entry.second.pAddress, status );
                    ret = QC_STATUS_FAIL;
                }
            }

            (void) m_memMap.Clear();
        }

        status = m_session->Destroy();
        if ( status != Status::SUCCESS )
        {
            ret = QC_STATUS_FAIL;
            QC_ERROR( "DepthFromStereo: Session destroy failed %d", ret );
        }
        m_session = nullptr;

        m_configIfs.Reset();
    }

    return ret;
}

}   // namespace Node
}   // namespace QC
