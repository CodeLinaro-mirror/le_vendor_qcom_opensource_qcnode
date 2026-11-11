
// Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
// SPDX-License-Identifier: BSD-3-Clause-Clear


#include "QC/Node/OpticalFlow.hpp"
#include "QC/Infras/Memory/UtilsBase.hpp"
#include "svBuffer.h"
#include <unistd.h>

// JSON Schema (Draft 2020-12) bodies, embedded as raw strings.
// The full GetOptions() output structure:
//   version      — QCNODE_OFL_VERSION packed integer (compile-time)
//   config       — self-contained Draft 2020-12 schema with $defs so the
//                  user can paste `config` into JEdison standalone.
//   buffers      — inputs/outputs descriptors, derived from the already-
//                  parsed static config (OpticalFlow_Config_t).
//   bufferIdMap  — logical buffer name -> globalBufferId mapping, taken
//                  from OpticalFlow_Config_t::bufferMap (fixed IDs; there
//                  is no JSON key to override them today).
//
// Design notes:
//   - config.$defs carries staticConfig and schemaVersion.
//   - config.properties.static.$ref → "#/$defs/staticConfig"
//   - Optical Flow has no SOC-specific gating (no processorType/coreId
//     fields) — every field is independently range/enum validated with no
//     cross-field conditional requirements, so no allOf is needed.
//   - ApplyDynamicConfig() is currently a TBD stub (accepts any "dynamic"
//     JSON, does nothing) — no dynamicConfig $defs entry is advertised
//     here until it actually does something; the schema should describe
//     real, working config, not planned config.
//   - globalMotionDetailThreshold exists on OpticalFlow_Config_t but is
//     never read from JSON in VerifyStaticConfig/ParseStaticConfig (always
//     stays at its 0.66f default) — omitted from the schema since it is
//     not actually part of the configurable surface.
//   - "name" is required: NodeConfigBase::VerifyAndSet (the shared base
//     class, not this node's own VerifyStaticConfig) rejects a config with
//     an empty/missing static.name on the first call, since it is needed
//     to initialise the logger. "id"/"schemaVersion" have no such
//     enforcement anywhere (base class or node-specific) and are left
//     optional. ParseStaticConfig's actual id default is UINT8_MAX, not
//     the 0 this node's own VerifyAndSet doc comment claims — a
//     pre-existing discrepancy, not something introduced here; id is
//     never read anywhere else in this file beyond being stored on
//     nodeId, so the mismatch has no functional effect.

static const std::string OPTICALFLOW_STATIC_CONFIG_SCHEMA = R"json({
    "type": "object",
    "title": "Optical Flow Static Config",
    "required": ["type", "name", "width", "height", "fps"],
    "additionalProperties": false,
    "properties": {
        "name":  { "type": "string", "minLength": 1,
                   "description": "Node unique name. Required by NodeConfigBase::VerifyAndSet (not by this node's own VerifyStaticConfig) to initialise the logger on the first call." },
        "type":  { "type": "string", "const": "OpticalFlow",
                   "description": "Node type identifier. Always \"OpticalFlow\" for this node." },
        "id":    { "type": "integer", "minimum": 0, "maximum": 255, "default": 255,
                   "description": "Node unique ID. Optional; not enforced anywhere. Stored on nodeId.id but never otherwise read." },
        "schemaVersion": { "$ref": "#/$defs/schemaVersion" },
        "executeMode": { "type": "string", "default": "sync", "enum": ["sync"],
                         "description": "Execution mode for ProcessFrameDescriptor. ParseStaticConfig hardcodes QC_EXECUTE_MODE_SYNC; there is no callback-driven async path at the static-config level." },
        "format": { "type": "string", "enum": ["nv12","nv12_ubwc"], "default": "nv12",
                    "description": "Input/output image format." },
        "width":  { "type": "integer", "exclusiveMinimum": 0,
                    "description": "Width in pixels of the I/O frame." },
        "height": { "type": "integer", "exclusiveMinimum": 0,
                    "description": "Height in pixels of the I/O frame." },
        "fps":    { "type": "integer", "exclusiveMinimum": 0, "default": 30,
                    "description": "Input frame rate, in frames per second." },
        "motionMapFormat": { "type": "integer", "minimum": 0, "maximum": 0, "default": 0,
                             "description": "Motion map output format. Only MOTION_FORMAT_12_LA (0) is currently defined." },
        "motionMapFracEn": { "type": "boolean", "default": true,
                             "description": "Enable fractional bits of motion vector values." },
        "motionMapUpscale": { "type": "integer", "minimum": 0, "maximum": 2, "default": 0,
                              "description": "Upscaling applied to the final motion vector output: 0=none, 1=2x, 2=4x." },
        "motionDirection": { "type": "integer", "minimum": 0, "maximum": 2, "default": 0,
                             "description": "Direction of local motion estimation: 0=forward, 1=backward, 2=bidirectional." },
        "motionMapStepSize": { "type": "integer", "minimum": 0, "maximum": 2, "default": 0,
                               "description": "Sampling step size for the motion map: 0=1, 1=2, 2=4." },
        "confidenceOutputEn": { "type": "boolean", "default": false,
                                "description": "Enable confidence map output." },
        "refinementLevel": { "type": "integer", "minimum": 0, "maximum": 1, "default": 1,
                             "description": "Refinement level for the output motion map: 0=none, 1=refined L1." },
        "chromaProcEn": { "type": "boolean", "default": false,
                          "description": "Enable chrominance processing." },
        "maskLowTextureEn": { "type": "boolean", "default": false,
                              "description": "Enable masking of low-texture regions." },
        "computationAccuracy": { "type": "integer", "minimum": 0, "maximum": 2, "default": 1,
                                 "description": "Underlying implementation accuracy: 0=low, 1=medium, 2=high." },
        "noiseScaleSrc": { "type": "number", "minimum": -1.0, "maximum": 1.0, "default": 0.0,
                           "description": "Source image noise scaling factor." },
        "noiseScaleDst": { "type": "number", "minimum": -1.0, "maximum": 1.0, "default": 0.0,
                           "description": "Destination image noise scaling factor." },
        "noiseOffsetSrc": { "type": "number", "minimum": -1.0, "maximum": 1.0, "default": 0.0,
                            "description": "Source image noise offset." },
        "noiseOffsetDst": { "type": "number", "minimum": -1.0, "maximum": 1.0, "default": 0.0,
                            "description": "Destination image noise offset." },
        "motionVarianceTolerance": { "type": "number", "minimum": 0.0, "maximum": 1.0, "default": 0.36,
                                     "description": "Motion variance tolerance." },
        "occlusionTolerance": { "type": "number", "minimum": 0.0, "maximum": 1.0, "default": 0.5,
                                "description": "Occlusion tolerance." },
        "initialPenalty": { "type": "number", "minimum": -1.0, "maximum": 1.0, "default": 0.19,
                            "description": "Initial penalty for motion propagation." },
        "edgePenalty": { "type": "number", "minimum": -1.0, "maximum": 1.0, "default": 0.08,
                         "description": "Edge penalty for motion calculation." },
        "smoothnessPenalty": { "type": "number", "minimum": -1.0, "maximum": 1.0, "default": 0.41,
                               "description": "Smoothness constraint penalty." },
        "neighborPenalty": { "type": "number", "minimum": -1.0, "maximum": 1.0, "default": 0.22,
                             "description": "Neighbor penalty for motion calculation." },
        "textureMetric": { "type": "integer", "minimum": 0, "maximum": 100, "default": 100,
                           "description": "Texture quality importance metric." },
        "edgeAlignMetric": { "type": "integer", "minimum": 0, "maximum": 100, "default": 100,
                             "description": "Edge alignment importance metric." },
        "motionVarianceMetric": { "type": "integer", "minimum": 0, "maximum": 100, "default": 100,
                                  "description": "Motion variance importance metric." },
        "occlusionMetric": { "type": "integer", "minimum": 0, "maximum": 100, "default": 100,
                             "description": "Occlusion consistency importance metric." },
        "segmentationThreshold": { "type": "number", "minimum": 0.0, "maximum": 1.0, "default": 0.5,
                                   "description": "Segmentation bias threshold." },
        "imageSharpnessThreshold": { "type": "number", "minimum": 0.0, "maximum": 1.0, "default": 0.4,
                                     "description": "Image sharpness threshold for edge detection." },
        "mvEdgeThreshold": { "type": "number", "minimum": 0.0, "maximum": 1.0, "default": 0.43,
                             "description": "Motion vector edge selection threshold." },
        "refinementThreshold": { "type": "number", "minimum": 0.0, "maximum": 1.0, "default": 0.75,
                                 "description": "Refinement threshold for motion vectors." },
        "textureThreshold": { "type": "number", "minimum": 0.0, "maximum": 1.0, "default": 0.167,
                              "description": "Texture threshold for low-texture region detection." },
        "lightingCondition": { "type": "integer", "minimum": 0, "maximum": 1, "default": 1,
                               "description": "Lighting condition for automotive platform: 0=low, 1=high." },
        "isFirstRequest": { "type": "boolean", "default": false,
                            "description": "Indicates whether this is the first request." },
        "requestId": { "type": "integer", "minimum": 0, "default": 0,
                       "description": "Unique identifier for the request." }
    },
    "examples": [
        {
            "type":   "OpticalFlow",
            "id":     0,
            "name":   "optical_flow",
            "format": "nv12",
            "width":  1920,
            "height": 1080,
            "fps":    30
        }
    ]
})json";

static const std::string OPTICALFLOW_SCHEMA_VERSION = R"json({
    "type": "string",
    "const": "1.0.0",
    "description": "Config schema version. Fixed at \"1.0.0\" for this node revision."
})json";

namespace QC
{
namespace Node
{

const NodeRegistrar<OpticalFlow> g_registerOpticalFlow{ QC_NODE_TYPE_EVA_OPTICAL_FLOW };

OpticalFlow_Config::OpticalFlow_Config()
{
    this->imageFormat = QC_IMAGE_FORMAT_NV12;
    this->motionMapFormat = MOTION_FORMAT_12_LA;
    this->width = 0;
    this->height = 0;
    this->frameRate = 30;
    this->motionMapFracEn = true;
    this->motionMapUpscale = MOTION_MAP_UPSCALE_NONE;
    this->motionDirection = MOTION_DIRECTION_FORWARD;
    this->motionMapStepSize = MOTION_MAP_STEP_SIZE_1;
    this->confidenceOutputEn = false;
    this->refinementLevel = REFINEMENT_LEVEL_REFINED_L1;
    this->chromaProcEn = false;
    this->maskLowTextureEn = false;
    this->computationAccuracy = COMPUTATION_ACCURACY_MEDIUM;
    this->noiseScaleSrc = 0.0f;
    this->noiseScaleDst = 0.0f;
    this->noiseOffsetSrc = 0.0f;
    this->noiseOffsetDst = 0.0f;
    this->motionVarianceTolerance = 0.36f;
    this->occlusionTolerance = 0.5f;
    this->edgePenalty = 0.08f;
    this->initialPenalty = 0.19f;
    this->neighborPenalty = 0.22f;
    this->smoothnessPenalty = 0.41f;
    this->textureMetric = 100;
    this->edgeAlignMetric = 100;
    this->motionVarianceMetric = 100;
    this->occlusionMetric = 100;
    this->segmentationThreshold = 0.5f;
    this->globalMotionDetailThreshold = 0.66f;
    this->imageSharpnessThreshold = this->chromaProcEn ? 0.0f : 0.4f;
    this->mvEdgeThreshold = 0.43f;
    this->refinementThreshold = 0.75f;
    this->textureThreshold = 0.167f;
    this->lightingCondition = LIGHTING_CONDITION_HIGH;
    this->isFirstRequest = false;
    this->requestId = 0;
}

OpticalFlow_Config::OpticalFlow_Config( const OpticalFlow_Config &rhs )
{
    (void) memcpy( this, &rhs, sizeof( rhs ) );
}

OpticalFlow_Config &OpticalFlow_Config::operator=( const OpticalFlow_Config &rhs )
{
    (void) memcpy( this, &rhs, sizeof( rhs ) );
    return *this;
}

QCStatus_e OpticalFlowConfigIfs::VerifyStaticConfig( DataTree &dt, std::string &errors )
{
    QCStatus_e status = QC_STATUS_OK;

    if ( ( dt.GetImageFormat( "format", QC_IMAGE_FORMAT_NV12 ) != QC_IMAGE_FORMAT_NV12 ) and
         ( dt.GetImageFormat( "format", QC_IMAGE_FORMAT_NV12 ) != QC_IMAGE_FORMAT_NV12_UBWC ) )
    {
        errors += "invalid image format, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    if ( static_cast<MotionMapFormat_e>(
                 dt.Get<uint8_t>( "motionMapFormat", MOTION_FORMAT_12_LA ) ) >= MOTION_FORMAT_MAX )
    {
        errors += "invalid motion map format, ";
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


    MotionMapUpscale_e motionMapUpscale = static_cast<MotionMapUpscale_e>(
            dt.Get<uint8_t>( "motionMapUpscale", MOTION_MAP_UPSCALE_NONE ) );
    if ( motionMapUpscale >= MOTION_MAP_UPSCALE_MAX )
    {
        errors += "motion map up scale out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    MotionDirection_e motionDirection = static_cast<MotionDirection_e>(
            dt.Get<uint8_t>( "motionDirection", MOTION_DIRECTION_FORWARD ) );
    if ( motionDirection >= MOTION_DIRECTION_MAX )
    {
        errors += "motion direction out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    MotionMapStepSize_e motionMapStepSize = static_cast<MotionMapStepSize_e>(
            dt.Get<uint8_t>( "motionMapStepSize", MOTION_MAP_STEP_SIZE_1 ) );
    if ( motionMapStepSize >= MOTION_MAP_STEP_SIZE_MAX )
    {
        errors += "motion map step size out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    RefinementLevel_e refinementLevel = static_cast<RefinementLevel_e>(
            dt.Get<uint8_t>( "refinementLevel", REFINEMENT_LEVEL_REFINED_L1 ) );
    if ( refinementLevel >= REFINEMENT_LEVEL_MAX )
    {
        errors += "refinement level out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    ComputationAccuracy_e computationAccuracy = static_cast<ComputationAccuracy_e>(
            dt.Get<uint8_t>( "computationAccuracy", COMPUTATION_ACCURACY_MEDIUM ) );
    if ( computationAccuracy >= COMPUTATION_ACCURACY_MAX )
    {
        errors += "computation accuracy out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t noiseScaleSrc = dt.Get<float32_t>( "noiseScaleSrc", 0.0f );
    if ( noiseScaleSrc < -1.0f or noiseScaleSrc > 1.0f )
    {
        errors += "feature noise tolerance for source image mulitplied by luma value, for when "
                  "noise increases along with luma out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t noiseScaleDst = dt.Get<float32_t>( "noiseScaleDst", 0.0f );
    if ( noiseScaleDst < -1.0f or noiseScaleDst > 1.0f )
    {
        errors += "feature noise tolerance for destination image mulitplied by luma value, for "
                  "when noise increases along with luma out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t noiseOffsetSrc = dt.Get<float32_t>( "noiseOffsetSrc", 0.0f );
    if ( noiseOffsetSrc < -1.0f or noiseOffsetSrc > 1.0f )
    {
        errors += "feature noise tolerance for source image, for when noise is fixed across image "
                  "out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t noiseOffsetDst = dt.Get<float32_t>( "noiseOffsetDst", 0.0f );
    if ( noiseOffsetDst < -1.0f or noiseOffsetDst > 1.0f )
    {
        errors += "feature noise tolerance for destination image, for when noise is fixed across "
                  "image out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t motionVarianceTolerance = dt.Get<float32_t>( "motionVarianceTolerance", 0.36f );
    if ( motionVarianceTolerance < 0.0f or motionVarianceTolerance > 1.0f )
    {
        errors += "motion variance tolerance out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t occlusionTolerance = dt.Get<float32_t>( "occlusionTolerance", 0.5f );
    if ( occlusionTolerance < 0.0f or occlusionTolerance > 1.0f )
    {
        errors += "occlusion tolerance out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t initialPenalty = dt.Get<float32_t>( "initialPenalty", 0.19f );
    if ( initialPenalty < -1.0f or initialPenalty > 1.0f )
    {
        errors += "initial penalty value out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t edgePenalty = dt.Get<float32_t>( "edgePenalty", 0.08f );
    if ( edgePenalty < -1.0f or edgePenalty > 1.0f )
    {
        errors += "edge penalty out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t smoothnessPenalty = dt.Get<float32_t>( "smoothnessPenalty", 0.41f );
    if ( smoothnessPenalty < -1.0f or smoothnessPenalty > 1.0f )
    {
        errors += "smoothness penalty out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t neighborPenalty = dt.Get<float32_t>( "neighborPenalty", 0.22f );
    if ( neighborPenalty < -1.0f or neighborPenalty > 1.0f )
    {
        errors += "neightbour penalty out of range, ";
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

    uint32_t motionVarianceMetric = dt.Get<uint32_t>( "motionVarianceMetric", 100 );
    if ( motionVarianceMetric < 0 or motionVarianceMetric > 100 )
    {
        errors += "motion variance metric out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint32_t occlusionMetric = dt.Get<uint32_t>( "occlusionMetric", 100 );
    if ( occlusionMetric < 0 or occlusionMetric > 100 )
    {
        errors += "occlusion metric out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t segmentationThreshold = dt.Get<float32_t>( "segmentationThreshold", 0.5f );
    if ( segmentationThreshold < 0.0f or segmentationThreshold > 1.0f )
    {
        errors += "segmentation threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t imageSharpnessThreshold = dt.Get<float32_t>( "imageSharpnessThreshold", 0.4f );
    if ( imageSharpnessThreshold < 0.0f or imageSharpnessThreshold > 1.0f )
    {
        errors += "image sharpness threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t mvEdgeThreshold = dt.Get<float32_t>( "mvEdgeThreshold", 0.43f );
    if ( mvEdgeThreshold < 0.0f or mvEdgeThreshold > 1.0f )
    {
        errors += "mv edge threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t refinementThreshold = dt.Get<float32_t>( "refinementThreshold", 0.75f );
    if ( refinementThreshold < 0.0f or refinementThreshold > 1.0f )
    {
        errors += "refinement threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    float32_t textureThreshold = dt.Get<float32_t>( "textureThreshold", 0.167f );
    if ( textureThreshold < 0.0f or textureThreshold > 1.0f )
    {
        errors += "texture threshold out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }


    LightingCondition_e lightingCondition = static_cast<LightingCondition_e>(
            dt.Get<uint8_t>( "lightingCondition", LIGHTING_CONDITION_HIGH ) );
    if ( lightingCondition >= LIGHTING_CONDITION_MAX )
    {
        errors += "lighting condition out of range, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    return status;
}


QCStatus_e OpticalFlowConfigIfs::ParseStaticConfig( DataTree &dt, std::string &errors )
{
    QCStatus_e status = VerifyStaticConfig( dt, errors );

    if ( QC_STATUS_OK == status )
    {
        m_config.nodeId.name = dt.Get<std::string>( "name", "" );
        m_config.nodeId.id = dt.Get<uint8_t>( "id", UINT8_MAX );

        m_config.imageFormat = dt.GetImageFormat( "format", QC_IMAGE_FORMAT_NV12 );
        m_config.motionMapFormat = static_cast<MotionMapFormat_e>(
                dt.Get<uint8_t>( "motionMapFormat", MOTION_FORMAT_12_LA ) );
        m_config.width = dt.Get<uint32_t>( "width", 0 );
        m_config.height = dt.Get<uint32_t>( "height", 0 );
        m_config.frameRate = dt.Get<uint32_t>( "fps", 30 );
        m_config.motionMapFracEn = dt.Get<bool>( "motionMapFracEn", true );
        m_config.motionMapUpscale = static_cast<MotionMapUpscale_e>(
                dt.Get<uint8_t>( "motionMapUpscale", MOTION_MAP_UPSCALE_NONE ) );
        m_config.motionDirection = static_cast<MotionDirection_e>(
                dt.Get<uint8_t>( "motionDirection", MOTION_DIRECTION_FORWARD ) );
        m_config.motionMapStepSize = static_cast<MotionMapStepSize_e>(
                dt.Get<uint8_t>( "motionMapStepSize", MOTION_MAP_STEP_SIZE_1 ) );
        m_config.confidenceOutputEn = dt.Get<bool>( "confidenceOutputEn", false );
        m_config.refinementLevel = static_cast<RefinementLevel_e>(
                dt.Get<uint8_t>( "refinementLevel", REFINEMENT_LEVEL_REFINED_L1 ) );
        m_config.chromaProcEn = dt.Get<bool>( "chromaProcEn", false );
        m_config.maskLowTextureEn = dt.Get<bool>( "maskLowTextureEn", false );
        m_config.computationAccuracy = static_cast<ComputationAccuracy_e>(
                dt.Get<uint8_t>( "computationAccuracy", COMPUTATION_ACCURACY_MEDIUM ) );
        m_config.noiseScaleSrc = dt.Get<float32_t>( "noiseScaleSrc", 0.0f );
        m_config.noiseScaleDst = dt.Get<float32_t>( "noiseScaleDst", 0.0f );
        m_config.noiseOffsetSrc = dt.Get<float32_t>( "noiseOffsetSrc", 0.0f );
        m_config.noiseOffsetDst = dt.Get<float32_t>( "noiseOffsetDst", 0.0f );
        m_config.motionVarianceTolerance = dt.Get<float32_t>( "motionVarianceTolerance", 0.36f );
        m_config.occlusionTolerance = dt.Get<float32_t>( "occlusionTolerance", 0.5f );
        m_config.initialPenalty = dt.Get<float32_t>( "initialPenalty", 0.19f );
        m_config.edgePenalty = dt.Get<float32_t>( "edgePenalty", 0.08f );
        m_config.smoothnessPenalty = dt.Get<float32_t>( "smoothnessPenalty", 0.41f );
        m_config.neighborPenalty = dt.Get<float32_t>( "neighborPenalty", 0.22f );
        m_config.textureMetric = dt.Get<uint32_t>( "textureMetric", 100 );
        m_config.edgeAlignMetric = dt.Get<uint32_t>( "edgeAlignMetric", 100 );
        m_config.motionVarianceMetric = dt.Get<uint32_t>( "motionVarianceMetric", 100 );
        m_config.occlusionMetric = dt.Get<uint32_t>( "occlusionMetric", 100 );
        m_config.segmentationThreshold = dt.Get<float32_t>( "segmentationThreshold", 0.5f );
        m_config.imageSharpnessThreshold = dt.Get<float32_t>( "imageSharpnessThreshold", 0.4f );
        m_config.mvEdgeThreshold = dt.Get<float32_t>( "mvEdgeThreshold", 0.43f );
        m_config.refinementThreshold = dt.Get<float32_t>( "refinementThreshold", 0.75f );
        m_config.textureThreshold = dt.Get<float32_t>( "textureThreshold", 0.167f );
        m_config.lightingCondition = static_cast<LightingCondition_e>(
                dt.Get<uint8_t>( "lightingCondition", LIGHTING_CONDITION_HIGH ) );
        m_config.isFirstRequest = dt.Get<bool>( "isFirstRequest", false );
        m_config.requestId = dt.Get<uint64_t>( "requestId", 0 );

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
            errors += "failed to derive optical flow input buffer properties, ";
            return status;
        }
        m_config.inputs = {
            { "referenceImage", QC_BUFFER_TYPE_IMAGE, inputProps },
            { "currentImage", QC_BUFFER_TYPE_IMAGE, inputProps },
        };
        const uint32_t motionHeight = ( ( m_config.height + 7U ) / 8U ) * 8U;
        const uint32_t motionWidth = ( ( m_config.width * 2U + 127U ) / 128U ) * 128U;
        const uint32_t confidenceWidth = ( ( m_config.width + 127U ) / 128U ) * 128U;
        m_config.outputs.clear();
        if ( ( MOTION_DIRECTION_FORWARD == m_config.motionDirection ) ||
             ( MOTION_DIRECTION_BIDIRECTIONAL == m_config.motionDirection ) )
        {
            m_config.outputs.push_back(
                    { "forwardMotion", QC_BUFFER_TYPE_TENSOR,
                      Memory::TensorProps_t( QC_TENSOR_TYPE_UINT_16,
                                             { 1U, motionHeight, motionWidth, 1U },
                                             QC_MEMORY_ALLOCATOR_DMA_EVA ) } );
        }
        if ( ( MOTION_DIRECTION_BACKWARD == m_config.motionDirection ) ||
             ( MOTION_DIRECTION_BIDIRECTIONAL == m_config.motionDirection ) )
        {
            m_config.outputs.push_back(
                    { "backwardMotion", QC_BUFFER_TYPE_TENSOR,
                      Memory::TensorProps_t( QC_TENSOR_TYPE_UINT_16,
                                             { 1U, motionHeight, motionWidth, 1U },
                                             QC_MEMORY_ALLOCATOR_DMA_EVA ) } );
        }
        if ( m_config.confidenceOutputEn )
        {
            if ( ( MOTION_DIRECTION_FORWARD == m_config.motionDirection ) ||
                 ( MOTION_DIRECTION_BIDIRECTIONAL == m_config.motionDirection ) )
            {
                m_config.outputs.push_back(
                        { "forwardConfidence", QC_BUFFER_TYPE_TENSOR,
                          Memory::TensorProps_t( QC_TENSOR_TYPE_UINT_8,
                                                 { 1U, motionHeight, confidenceWidth, 1U },
                                                 QC_MEMORY_ALLOCATOR_DMA_EVA ) } );
            }
            if ( ( MOTION_DIRECTION_BACKWARD == m_config.motionDirection ) ||
                 ( MOTION_DIRECTION_BIDIRECTIONAL == m_config.motionDirection ) )
            {
                m_config.outputs.push_back(
                        { "backwardConfidence", QC_BUFFER_TYPE_TENSOR,
                          Memory::TensorProps_t( QC_TENSOR_TYPE_UINT_8,
                                                 { 1U, motionHeight, confidenceWidth, 1U },
                                                 QC_MEMORY_ALLOCATOR_DMA_EVA ) } );
            }
        }
    }

    return status;
}


QCStatus_e OpticalFlowConfigIfs::ApplyDynamicConfig( DataTree &dt, std::string &errors )
{
    // TBD in phase 2
    QCStatus_e status = QC_STATUS_OK;
    return status;
}

QCStatus_e OpticalFlowConfigIfs::VerifyAndSet( const std::string config, std::string &errors )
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

QCStatus_e OpticalFlowConfigIfs::LoadJson( const std::string &json, DataTree &dt )
{
    std::string errors;
    QCStatus_e status = dt.Load( json, errors );
    if ( QC_STATUS_OK != status )
    {
        QC_LOG_ERROR( "OpticalFlowConfigIfs::LoadJson failed (status=%d): %s", status,
                      errors.c_str() );
        dt = DataTree();
    }
    return status;
}

// Serializes one QCBufferDescriptorInfo_t into the buffer-descriptor shape
// used by buffers.inputs/outputs. OpticalFlow has both image inputs
// (referenceImage/currentImage) and tensor outputs (forward/backward
// motion and confidence), so both variants are handled here.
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
        std::vector<uint32_t> dims( pTensorProps->dims, pTensorProps->dims + pTensorProps->numDims );
        entry.Set<uint32_t>( "tensorProps.dims", dims );
        entry.Set<uint32_t>( "tensorProps.numDims", pTensorProps->numDims );
    }

    return entry;
}

// Build the node's {name, id} mapping from logical buffer name to
// globalBufferId. There is no JSON key to override these IDs —
// OpticalFlowBufferMapping_t's defaults (referenceImage=0, currentImage=1,
// forwardMotion=2, backwardMotion=3, forwardConfidence=4,
// backwardConfidence=5) are the only IDs ProcessFrameDescriptor ever looks
// up against. Looked up by name rather than hardcoded per-direction
// blocks, so this naturally matches whichever inputs/outputs
// ParseStaticConfig actually populated for the current motionDirection/
// confidenceOutputEn combination.
static std::vector<DataTree> BuildBufferIdMap( const OpticalFlow_Config_t &config )
{
    std::vector<DataTree> result;
    const OpticalFlowBufferMapping_t &bufferMap = config.bufferMap;

    auto lookupId = [&bufferMap]( const std::string &name ) -> uint32_t {
        uint32_t id = UINT32_MAX;
        if ( "referenceImage" == name )
        {
            id = bufferMap.referenceImageBufferId;
        }
        else if ( "currentImage" == name )
        {
            id = bufferMap.currentImageBufferId;
        }
        else if ( "forwardMotion" == name )
        {
            id = bufferMap.fwdMotionBufferId;
        }
        else if ( "backwardMotion" == name )
        {
            id = bufferMap.bwdMotionBufferId;
        }
        else if ( "forwardConfidence" == name )
        {
            id = bufferMap.fwdConfBufferId;
        }
        else if ( "backwardConfidence" == name )
        {
            id = bufferMap.bwdConfBufferId;
        }
        else
        {
            /* unknown name; leave id as UINT32_MAX */
        }
        return id;
    };

    for ( auto &info : config.inputs )
    {
        DataTree entry;
        entry.Set<std::string>( "name", info.name );
        entry.Set<uint32_t>( "id", lookupId( info.name ) );
        result.push_back( entry );
    }
    for ( auto &info : config.outputs )
    {
        DataTree entry;
        entry.Set<std::string>( "name", info.name );
        entry.Set<uint32_t>( "id", lookupId( info.name ) );
        result.push_back( entry );
    }

    return result;
}

QCStatus_e OpticalFlowConfigIfs::GetOptions( std::string &options )
{
    QCStatus_e status = QC_STATUS_OK;

    if ( false == m_bSchemaLoaded )
    {
        DataTree staticSchema;
        DataTree schemaVersion;
        QCStatus_e loadStatus = QC_STATUS_OK;

        loadStatus = LoadJson( OPTICALFLOW_STATIC_CONFIG_SCHEMA, staticSchema );
        if ( QC_STATUS_OK == loadStatus )
        {
            loadStatus = LoadJson( OPTICALFLOW_SCHEMA_VERSION, schemaVersion );
        }

        if ( QC_STATUS_OK != loadStatus )
        {
            QC_ERROR( "OpticalFlowConfigIfs: failed to parse one of the file-scope schema "
                      "literals; m_options remains empty." );
            status = loadStatus;
        }
        else
        {
            m_optionsTree.Set<uint32_t>( "version", QCNODE_OFL_VERSION );

            m_optionsTree.Set<std::string>( "config.$schema",
                                            "https://json-schema.org/draft/2020-12/schema" );
            m_optionsTree.Set<std::string>( "config.type", "object" );
            std::vector<std::string> configRequired = { "static" };
            m_optionsTree.Set( "config.required", configRequired );
            m_optionsTree.Set<std::string>( "config.properties.static.$ref",
                                            "#/$defs/staticConfig" );
            m_optionsTree.Set<bool>( "config.additionalProperties", false );

            m_optionsTree.Set( "config.$defs.staticConfig", staticSchema );
            m_optionsTree.Set( "config.$defs.schemaVersion", schemaVersion );

            // buffers / bufferIdMap — empty placeholders until the block
            // below (populated unconditionally since Optical Flow has no
            // externally-loaded model; buffer info is cheap to derive from
            // the already-parsed static config).
            std::vector<DataTree> emptyArr;
            m_optionsTree.Set( "buffers.inputs", emptyArr );
            m_optionsTree.Set( "buffers.outputs", emptyArr );
            m_optionsTree.Set( "bufferIdMap", emptyArr );

            m_options = m_optionsTree.Dump();
            m_bSchemaLoaded = true;
        }
    }

    // m_config is a plain member (not behind a pointer that could be
    // null), so buffers/bufferIdMap are simply recomputed fresh from
    // m_config.inputs/outputs on every call rather than cached. Before a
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

        // Always rebuilt (not gated on inputs being non-empty): BuildBufferIdMap
        // naturally returns an empty vector when inputs/outputs are both empty,
        // which is exactly what's needed after Reset() clears m_config -- a
        // guard here would leave bufferIdMap stuck at its last non-empty value.
        std::vector<DataTree> globalMap = BuildBufferIdMap( m_config );
        m_optionsTree.Set( "bufferIdMap", globalMap );

        m_options = m_optionsTree.Dump();
    }

    options = m_options;
    return status;
}

void OpticalFlowConfigIfs::Reset()
{
    // Not m_config = OpticalFlow_Config_t(): operator= does a raw memcpy
    // (see above), which would skip m_config's existing inputs/outputs
    // vector destructors and leak their buffers. Clearing only the two
    // fields GetOptions() actually reads is both sufficient and safe.
    m_config.inputs.clear();
    m_config.outputs.clear();
}


PixelFormat OpticalFlow::GetInputImageFormat( QCImageFormat_e imageFormat )
{
    PixelFormat format = SV::PixelFormat::NV12;

    switch ( imageFormat )
    {
        case QC_IMAGE_FORMAT_NV12:
        {
            format = SV::PixelFormat::NV12;
            break;
        }
        case QC_IMAGE_FORMAT_NV12_UBWC:
        {
            format = SV::PixelFormat::NV12_UBWC;
            break;
        }
        default:
        {
            QC_ERROR( "OpticalFlow: Unsupport color format: %d. Setting defalut color format",
                      imageFormat );
            break;
        }
    }

    return format;
}


PixelFormat OpticalFlow::GetMotionMapFormat( MotionMapFormat_e motionMapFormat )
{
    PixelFormat format = PixelFormat::MOTION_MAP_12_LA;

    switch ( motionMapFormat )
    {
        case MOTION_FORMAT_12_LA:
        {
            format = PixelFormat::MOTION_MAP_12_LA;
            break;
        }
        default:
        {
            QC_ERROR( "OpticalFlow: Unsupport color format: %d. Setting default color format",
                      motionMapFormat );
            break;
        }
    }

    return format;
}


QCStatus_e OpticalFlow::UpdateIconfig( LME::ConfigMap &configMap,
                                       const OpticalFlow_Config_t &configuration )
{
    QCStatus_e ret = QC_STATUS_OK;
    ConfigMapStatus status = ConfigMapStatus::SUCCESS;

    status = configMap.Set( LME::ConfigId::AVERAGE_FPS, configuration.frameRate );
    if ( status != ConfigMapStatus::SUCCESS )
    {
        QC_ERROR( "OpticalFlow: Failed to set AVERAGE_FPS: %d", status );
        ret = QC_STATUS_FAIL;
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( LME::ConfigId::SRC_IMAGE_INFO, &m_imageInfo );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set SRC_IMAGE_INFO: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( LME::ConfigId::DST_IMAGE_INFO, &m_imageInfo );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set DST_IMAGE_INFO: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( LME::ConfigId::MOTION_MAP_FORMAT,
                                GetMotionMapFormat( configuration.motionMapFormat ) );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set MOTION_MAP_FORMAT: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( LME::ConfigId::MOTION_MAP_FRAC_EN, configuration.motionMapFracEn );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set MOTION_MAP_FRAC_EN: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( configuration.motionMapUpscale == MOTION_MAP_UPSCALE_NONE )
        {
            status =
                    configMap.Set( LME::ConfigId::MOTION_MAP_UPSCALE, LME::MotionMapUpscale::NONE );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set MOTION_MAP_UPSCALE: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else if ( configuration.motionMapUpscale == MOTION_MAP_UPSCALE_2 )
        {
            status = configMap.Set( LME::ConfigId::MOTION_MAP_UPSCALE,
                                    LME::MotionMapUpscale::UPSCALE_2 );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set MOTION_MAP_UPSCALE: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else
        {
            status = configMap.Set( LME::ConfigId::MOTION_MAP_UPSCALE,
                                    LME::MotionMapUpscale::UPSCALE_4 );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set MOTION_MAP_UPSCALE: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( configuration.motionMapStepSize == MOTION_MAP_STEP_SIZE_1 )
        {
            status = configMap.Set( LME::ConfigId::MOTION_MAP_STEP_SIZE,
                                    LME::MotionMapStepSize::STEP_1 );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set MOTION_MAP_STEP_SIZE: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else if ( configuration.motionMapStepSize == MOTION_MAP_STEP_SIZE_2 )
        {
            status = configMap.Set( LME::ConfigId::MOTION_MAP_STEP_SIZE,
                                    LME::MotionMapStepSize::STEP_2 );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set MOTION_MAP_STEP_SIZE: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else
        {
            status = configMap.Set( LME::ConfigId::MOTION_MAP_STEP_SIZE,
                                    LME::MotionMapStepSize::STEP_4 );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set MOTION_MAP_STEP_SIZE: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( configuration.motionDirection == MOTION_DIRECTION_FORWARD )
        {
            status =
                    configMap.Set( LME::ConfigId::MOTION_DIRECTION, LME::MotionDirection::FORWARD );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set MOTION_DIRECTION: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else if ( configuration.motionDirection == MOTION_DIRECTION_BACKWARD )
        {
            status = configMap.Set( LME::ConfigId::MOTION_DIRECTION,
                                    LME::MotionDirection::BACKWARD );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set MOTION_DIRECTION: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else
        {
            status = configMap.Set( LME::ConfigId::MOTION_DIRECTION,
                                    LME::MotionDirection::BIDIRECTIONAL );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set MOTION_DIRECTION: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( LME::ConfigId::CONFIDENCE_OUTPUT_EN,
                                configuration.confidenceOutputEn );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set CONFIDENCE_OUTPUT_EN: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( configuration.refinementLevel == REFINEMENT_LEVEL_NONE )
        {
            status = configMap.Set( LME::ConfigId::REFINEMENT_LEVEL, LME::RefinementLevel::NONE );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set REFINEMENT_LEVEL: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else
        {
            status = configMap.Set( LME::ConfigId::REFINEMENT_LEVEL,
                                    LME::RefinementLevel::REFINED_L1 );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set REFINEMENT_LEVEL: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMap.Set( LME::ConfigId::CHROMA_PROC_EN, configuration.chromaProcEn );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set CHROMA_PROC_EN: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status =
                configMap.Set( LME::ConfigId::MASK_LOW_TEXTURE_EN, configuration.maskLowTextureEn );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set MASK_LOW_TEXTURE_EN: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( configuration.computationAccuracy == COMPUTATION_ACCURACY_LOW )
        {
            status = configMap.Set( LME::ConfigId::COMPUTATION_ACCURACY,
                                    LME::ComputationAccuracy::LOW );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set COMPUTATION_ACCURACY: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else if ( configuration.computationAccuracy == COMPUTATION_ACCURACY_MEDIUM )
        {
            status = configMap.Set( LME::ConfigId::COMPUTATION_ACCURACY,
                                    LME::ComputationAccuracy::MEDIUM );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set COMPUTATION_ACCURACY: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else
        {
            status = configMap.Set( LME::ConfigId::COMPUTATION_ACCURACY,
                                    LME::ComputationAccuracy::HIGH );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set COMPUTATION_ACCURACY: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }

    return ret;
}

QCStatus_e OpticalFlow::ValidateImageDesc( const ImageDescriptor_t &imgDesc,
                                           const OpticalFlow_Config_t &config )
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

QCStatus_e OpticalFlow::SetInitialFrameConfig( LME::ConfigMap &configMapFrame,
                                               const OpticalFlow_Config_t &configuration )
{
    QCStatus_e ret = QC_STATUS_OK;
    ConfigMapStatus status = ConfigMapStatus::SUCCESS;

    noiseTolerances.nScaleSrc = configuration.noiseScaleSrc;
    noiseTolerances.nScaleDst = configuration.noiseScaleDst;
    noiseTolerances.nOffsetSrc = configuration.noiseOffsetSrc;
    noiseTolerances.nOffsetDst = configuration.noiseOffsetDst;
    penalties.nInitialPenalty = configuration.initialPenalty;
    penalties.nEdgePenalty = configuration.edgePenalty;
    penalties.nNeighborPenalty = configuration.neighborPenalty;
    penalties.nSmoothnessPenalty = configuration.smoothnessPenalty;

    status = configMapFrame.Set( LME::ConfigId::NOISE_TOLERANCES, &noiseTolerances );
    if ( status != ConfigMapStatus::SUCCESS )
    {
        QC_ERROR( "OpticalFlow: Failed to set NOISE_TOLERANCES: %d", status );
        ret = QC_STATUS_FAIL;
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::MOTION_VARIANCE_TOLERANCE,
                                     configuration.motionVarianceTolerance );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set MOTION_VARIANCE_TOLERANCE: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::OCCLUSION_TOLERANCE,
                                     configuration.occlusionTolerance );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set OCCLUSION_TOLERANCE: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::PENALTIES, &penalties );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set PENALTIES: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::TEXTURE_METRIC, configuration.textureMetric );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set TEXTURE_METRIC: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::EDGE_ALIGN_METRIC,
                                     configuration.edgeAlignMetric );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set EDGE_ALIGN_METRIC: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::MOTION_VARIANCE_METRIC,
                                     configuration.motionVarianceMetric );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set MOTION_VARIANCE_METRIC: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::OCCLUSION_METRIC,
                                     configuration.occlusionMetric );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set OCCLUSION_METRIC: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::SEGMENTATION_THRESHOLD,
                                     configuration.segmentationThreshold );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set SEGMENTATION_THRESHOLD: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::IMAGE_SHARPNESS_THRESHOLD,
                                     configuration.imageSharpnessThreshold );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set IMAGE_SHARPNESS_THRESHOLD: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::MV_EDGE_THRESHOLD,
                                     configuration.mvEdgeThreshold );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set MV_EDGE_THRESHOLD: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::REFINEMENT_THRESHOLD,
                                     configuration.refinementThreshold );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set REFINEMENT_THRESHOLD: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::TEXTURE_THRESHOLD,
                                     configuration.textureThreshold );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set TEXTURE_THRESHOLD: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( configuration.lightingCondition == LIGHTING_CONDITION_LOW )
        {
            status = configMapFrame.Set( LME::ConfigId::LIGHTING_CONDITION,
                                         LME::LightingCondition::LOW );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set LIGHTING_CONDITION: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
        else
        {
            status = configMapFrame.Set( LME::ConfigId::LIGHTING_CONDITION,
                                         LME::LightingCondition::HIGH );
            if ( status != ConfigMapStatus::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: Failed to set LIGHTING_CONDITION: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status =
                configMapFrame.Set( LME::ConfigId::IS_FIRST_REQUEST, configuration.isFirstRequest );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set IS_FIRST_REQUEST: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        status = configMapFrame.Set( LME::ConfigId::REQUEST_ID, configuration.requestId );
        if ( status != ConfigMapStatus::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to set REQUEST_ID: %d", status );
            ret = QC_STATUS_FAIL;
        }
    }

    return ret;
}

QCStatus_e OpticalFlow::RegisterMemory( const BufferDescriptor_t &bufferDesc, Buffer &pBuff )
{
    QCStatus_e ret = QC_STATUS_OK;
    Status eStatus = Status::EFAIL;
    Buffer buff;

    if ( bufferDesc.pBuf == nullptr )
    {
        QC_ERROR( "OpticalFlow: Buffer data ptr is nullptr" );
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
            QC_DEBUG( "OpticalFlow: Buffer not found in map" );
            QC_DEBUG( "OpticalFlow: Buffer size %d", bufferDesc.GetDataSize() );
            QC_DEBUG( "OpticalFlow: Buffer offset %d", bufferDesc.offset );
            QC_DEBUG( "OpticalFlow: Buffer dmahandle %lu", bufferDesc.dmaHandle );

            buff.nSize = static_cast<uint32_t>( bufferDesc.GetDataSize() );
            buff.nOffset = static_cast<uint32_t>( bufferDesc.offset );
            buff.pAddress = bufferDesc.pBuf;
            buff.hHandle = (BufferHandle) bufferDesc.dmaHandle;

            eStatus = BufferRegister( m_session, buff );
            if ( eStatus != Status::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: memory register(%p) failed: %d", bufferDesc.GetDataPtr(),
                          eStatus );
                ret = QC_STATUS_FAIL;
            }
            else
            {
                ret = m_memMap.Insert( bufferDesc.GetDataPtr(), buff );
                if ( QC_STATUS_OK != ret )
                {
                    QC_ERROR( "OpticalFlow: memory map insert failed (%u max entries): %d",
                              QC_NODE_OF_MAX_BUFFERS, ret );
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

QCStatus_e OpticalFlow::Initialize( QCNodeInit_t &config )
{
    QCStatus_e ret = QC_STATUS_OK;

    std::string errors;
    Status eStatus = Status::SUCCESS;
    PixelFormat format;
    const OpticalFlow_Config_t &configuration =
            dynamic_cast<const OpticalFlow_Config_t &>( GetConfigurationIfs().Get() );

    ret = GetConfigurationIfs().VerifyAndSet( config.config, errors );

    if ( ret == QC_STATUS_OK )
    {
        ret = NodeBase::Init( GetConfigurationIfs().Get().nodeId );
    }
    else
    {
        QC_ERROR( "OpticalFlow: config error: %s", errors.c_str() );
    }

    if ( ret == QC_STATUS_OK )
    {
        std::string sessionName{ "OPTICAL_FLOW" };
        m_sessionConfigMap.Set( Session::ConfigId::NAME, &sessionName );
        m_sessionConfigMap.Set( Session::ConfigId::TYPE, Session::Type::CV );
        m_sessionConfigMap.Set( Session::ConfigId::PRIORITY, Session::Priority::REALTIME_MED );

        format = GetInputImageFormat( configuration.imageFormat );

        eStatus = ImageInfoQuery( format, configuration.width, configuration.height, m_imageInfo );
        if ( eStatus != Status::SUCCESS )
        {
            QC_ERROR( "OpticalFlow: Failed to get image info: %d", eStatus );
            ret = QC_STATUS_FAIL;
        }
        else
        {
            QC_DEBUG( "OpticalFlow: Successfully retreived image info" );
        }
    }
    else
    {
        QC_ERROR( "OpticalFlow: Failure to initialize node" );
    }

    if ( ret == QC_STATUS_OK )
    {
        m_session = Session::Create( m_sessionConfigMap, nullptr, nullptr );
        if ( m_session == nullptr )
        {
            QC_ERROR( "OpticalFlow: Failed to create session" );
            ret = QC_STATUS_FAIL;
        }
        else
        {
            QC_DEBUG( "OpticalFlow: Successfully created session %d", ret );
        }
    }

    if ( ret == QC_STATUS_OK )
    {
        ret = UpdateIconfig( m_configMap, configuration );
        if ( ret == QC_STATUS_OK )
        {
            m_state = QC_OBJECT_STATE_READY;
        }
        else
        {
            QC_ERROR( "OpticalFlow: UpdateIconfig failed" );
        }
    }


    if ( ret == QC_STATUS_OK )
    {
        m_Lme = LME::Create( m_session, m_configMap );
        if ( m_Lme == nullptr )
        {
            ret = QC_STATUS_FAIL;
            QC_ERROR( "OpticalFlow: LME creation failed %d", ret );
            Status status = m_session->Destroy();
            if ( status != Status::SUCCESS )
            {
                ret = QC_STATUS_FAIL;
                QC_ERROR( "OpticalFlow: Session destroy failed %d", ret );
            }
            m_session = nullptr;
        }
    }

    return ret;
}

QCStatus_e OpticalFlow::Start()
{
    QCStatus_e ret = QC_STATUS_OK;
    Status status = Status::SUCCESS;
    const OpticalFlow_Config_t &configuration =
            dynamic_cast<const OpticalFlow_Config_t &>( GetConfigurationIfs().Get() );

    if ( m_state != QC_OBJECT_STATE_READY )
    {
        QC_ERROR( "OpticalFlow: Start is not allowed when in state %d!", m_state );
        ret = QC_STATUS_BAD_STATE;
    }
    else
    {
        status = m_session->Start();
        if ( status != Status::SUCCESS )
        {
            ret = QC_STATUS_FAIL;
            QC_ERROR( "OpticalFlow: Session start failed %d", ret );
        }
        if ( ret == QC_STATUS_OK )
        {
            ret = SetInitialFrameConfig( m_configMap, configuration );
            if ( ret == QC_STATUS_OK )
            {
                m_state = QC_OBJECT_STATE_RUNNING;
            }
            else
            {
                QC_ERROR( "OpticalFlow: SetInitialFrameConfig failed" );
            }
        }
    }

    return ret;
}

QCStatus_e OpticalFlow::ProcessFrameDescriptor( QCFrameDescriptorNodeIfs &frameDesc )
{
    QCStatus_e ret = QC_STATUS_OK;
    Status status = Status::EFAIL;
    Buffer refMem;
    Buffer curMem;
    Buffer fwdMvMem;
    Buffer bwdMvMem;
    Buffer fwdConfMem;
    Buffer bwdConfMem;
    LME::Output sOutputFrwd = {};
    LME::Output sOutputBkwd = {};
    LME::Input sInput = {};

    if ( m_state != QC_OBJECT_STATE_RUNNING )
    {
        QC_ERROR( "OpticalFlow: Execute is not allowed when in state %d!", m_state );
        ret = QC_STATUS_BAD_STATE;
    }
    else
    {
        const OpticalFlow_Config_t &configuration =
                dynamic_cast<const OpticalFlow_Config_t &>( GetConfigurationIfs().Get() );
        const OpticalFlowBufferMapping_t &bufferMap = configuration.bufferMap;

        const ImageDescriptor_t *pRefImgDesc = dynamic_cast<const ImageDescriptor_t *>(
                &frameDesc.GetBuffer( bufferMap.referenceImageBufferId ) );
        const ImageDescriptor_t *pCurImgDesc = dynamic_cast<const ImageDescriptor_t *>(
                &frameDesc.GetBuffer( bufferMap.currentImageBufferId ) );
        const TensorDescriptor_t *pFwdMvDesc = dynamic_cast<const TensorDescriptor_t *>(
                &frameDesc.GetBuffer( bufferMap.fwdMotionBufferId ) );
        const TensorDescriptor_t *pBwdMvDesc = dynamic_cast<const TensorDescriptor_t *>(
                &frameDesc.GetBuffer( bufferMap.bwdMotionBufferId ) );

        if ( pRefImgDesc == nullptr )
        {
            QC_ERROR( "invalid reference image buffer (id %u)", bufferMap.referenceImageBufferId );
            ret = QC_STATUS_FAIL;
        }

        if ( pCurImgDesc == nullptr )
        {
            QC_ERROR( "invalid current image buffer (id %u)", bufferMap.currentImageBufferId );
            ret = QC_STATUS_FAIL;
        }

        if ( ret == QC_STATUS_OK )
        {
            ret = ValidateImageDesc( *pRefImgDesc, configuration );
        }

        if ( ret == QC_STATUS_OK )
        {
            ret = ValidateImageDesc( *pCurImgDesc, configuration );
        }

        if ( ret == QC_STATUS_OK )
        {
            ret = RegisterMemory( *pRefImgDesc, refMem );
        }

        if ( ret == QC_STATUS_OK )
        {
            ret = RegisterMemory( *pCurImgDesc, curMem );
        }

        if ( ret == QC_STATUS_OK )
        {
            if ( ( pFwdMvDesc != nullptr ) and
                 ( ( configuration.motionDirection == MOTION_DIRECTION_FORWARD ) or
                   ( configuration.motionDirection == MOTION_DIRECTION_BIDIRECTIONAL ) ) )
            {
                ret = RegisterMemory( *pFwdMvDesc, fwdMvMem );
                if ( ret == QC_STATUS_OK )
                {
                    sOutputFrwd.sMotionMap.sBuffer = fwdMvMem;
                }
            }
        }

        if ( ret == QC_STATUS_OK )
        {
            if ( ( pBwdMvDesc != nullptr ) and
                 ( ( configuration.motionDirection == MOTION_DIRECTION_BACKWARD ) or
                   ( configuration.motionDirection == MOTION_DIRECTION_BIDIRECTIONAL ) ) )
            {
                ret = RegisterMemory( *pBwdMvDesc, bwdMvMem );
                if ( ret == QC_STATUS_OK )
                {
                    sOutputBkwd.sMotionMap.sBuffer = bwdMvMem;
                }
            }
        }

        if ( ret == QC_STATUS_OK )
        {
            if ( configuration.confidenceOutputEn == true )
            {
                const TensorDescriptor_t *pFwdConfDesc = dynamic_cast<const TensorDescriptor_t *>(
                        &frameDesc.GetBuffer( bufferMap.fwdConfBufferId ) );
                const TensorDescriptor_t *pBwdConfDesc = dynamic_cast<const TensorDescriptor_t *>(
                        &frameDesc.GetBuffer( bufferMap.bwdConfBufferId ) );
                if ( ( configuration.motionDirection == MOTION_DIRECTION_FORWARD ) or
                     ( configuration.motionDirection == MOTION_DIRECTION_BIDIRECTIONAL ) )
                {
                    if ( pFwdConfDesc == nullptr )
                    {
                        QC_ERROR( "invalid fwd confidence tensor buffer (id %u)",
                                  bufferMap.fwdConfBufferId );
                        ret = QC_STATUS_FAIL;
                    }
                    else
                    {
                        ret = RegisterMemory( *pFwdConfDesc, fwdConfMem );
                        if ( ret == QC_STATUS_OK )
                        {
                            sOutputFrwd.sConfMap.sBuffer = fwdConfMem;
                        }
                    }
                }
                if ( ( configuration.motionDirection == MOTION_DIRECTION_BACKWARD ) or
                     ( configuration.motionDirection == MOTION_DIRECTION_BIDIRECTIONAL ) )
                {
                    if ( pBwdConfDesc == nullptr )
                    {
                        QC_ERROR( "invalid bwd confidence tensor buffer (id %u)",
                                  bufferMap.bwdConfBufferId );
                        ret = QC_STATUS_FAIL;
                    }
                    else
                    {
                        ret = RegisterMemory( *pBwdConfDesc, bwdConfMem );
                        if ( ret == QC_STATUS_OK )
                        {
                            sOutputBkwd.sConfMap.sBuffer = bwdConfMem;
                        }
                    }
                }
            }
        }

        if ( ret == QC_STATUS_OK )
        {
            sInput.sSrcImage.sImageInfo = m_imageInfo;
            sInput.sDstImage.sImageInfo = m_imageInfo;
            sInput.sSrcImage.sBuffer = refMem;
            sInput.sDstImage.sBuffer = curMem;


            status = m_Lme->SubmitSync( sInput, sOutputFrwd, sOutputBkwd, m_configMap );
            if ( status != Status::SUCCESS )
            {
                QC_ERROR( "OpticalFlow: LME_Sync failed: %d", status );
                ret = QC_STATUS_FAIL;
            }
        }
    }
    return ret;
}

QCStatus_e OpticalFlow::Stop()
{
    QCStatus_e ret = QC_STATUS_OK;
    Status status = Status::SUCCESS;

    if ( m_state != QC_OBJECT_STATE_RUNNING )
    {
        QC_ERROR( "OpticalFlow: Stop is not allowed when in state %d!", m_state );
        ret = QC_STATUS_BAD_STATE;
    }
    else
    {
        status = m_session->Stop();
        if ( status != Status::SUCCESS )
        {
            ret = QC_STATUS_FAIL;
            QC_ERROR( "OpticalFlow: Failed to stop Session: %d", ret );
        }

        if ( ret == QC_STATUS_OK )
        {
            m_state = QC_OBJECT_STATE_READY;
        }
    }

    return ret;
}

QCStatus_e OpticalFlow::DeInitialize()
{
    QCStatus_e ret = QC_STATUS_OK;
    Status status = Status::SUCCESS;

    if ( m_state != QC_OBJECT_STATE_READY )
    {
        QC_ERROR( "OpticalFlow: Deinitialize is not allowed when in state %d!", m_state );
        ret = QC_STATUS_BAD_STATE;
    }
    else
    {
        status = m_Lme->Destroy();
        if ( status != Status::SUCCESS )
        {
            ret = QC_STATUS_FAIL;
            QC_ERROR( "OpticalFlow: Failed to destroy stereo disparity: %d", ret );
        }

        {
            const std::lock_guard<std::mutex> lock( m_memMapMutex );

            for ( auto &entry : m_memMap )
            {
                status = BufferDeregister( m_session, entry.second );
                if ( status != Status::SUCCESS )
                {
                    QC_ERROR( "OpticalFlow: Mem Deregister(%p) failed: %d", entry.second.pAddress,
                              status );
                    ret = QC_STATUS_FAIL;
                }
            }

            (void) m_memMap.Clear();
        }

        status = m_session->Destroy();
        if ( status != Status::SUCCESS )
        {
            ret = QC_STATUS_FAIL;
            QC_ERROR( "OpticalFlow: Session destroy failed %d", ret );
        }
        m_session = nullptr;

        m_configIfs.Reset();
    }

    return ret;
}

}   // namespace Node
}   // namespace QC
