// Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
// SPDX-License-Identifier: BSD-3-Clause-Clear

#include "QC/Node/Voxelization.hpp"
#include "VoxelizationImpl.hpp"

// JSON Schema (Draft 2020-12) bodies, embedded as raw strings.
// The full GetOptions() output structure:
//   version      — QCNODE_VOXELIZATION_VERSION packed integer (compile-time)
//   config       — self-contained Draft 2020-12 schema with $defs so the user
//                  can paste `config` into JEdison standalone.
//   buffers      — inputs/outputs tensor descriptors, derived from the
//                  already-parsed static config (VoxelizationImplConfig_t).
//   bufferIdMap  — logical buffer name -> globalBufferId mapping.
//
// Design notes:
//   - config.$defs carries staticConfig, schemaVersion, nonEmptyString.
//   - config.properties.static.$ref → "#/$defs/staticConfig"
//   - Per-SOC constraints (processorType enum) expressed via allOf if/then
//     branches keyed on socId.
//   - Voxelization has no externally-loaded model and no dynamic config —
//     only staticConfig is defined here, and buffers/bufferIdMap are
//     recomputed fresh on every GetOptions() call (not cached behind a
//     one-shot "built" flag) since they're cheap to derive from the
//     already-parsed static config.

static const std::string VOXELIZATION_STATIC_CONFIG_SCHEMA = R"json({
    "type": "object",
    "title": "Voxelization Static Config",
    "required": ["schemaVersion", "type", "name", "id", "socId", "outputPlrBufferIds",
                 "outputFeatureBufferIds", "maxPointNum", "maxPlrNum", "maxPointNumPerPlr",
                 "outputFeatureDimNum", "inputMode", "Xsize", "Ysize", "Zsize"],
    "additionalProperties": false,
    "properties": {
        "name":          { "type": "string", "description": "Node unique name." },
        "type":          { "type": "string", "const": "Voxelization",
                           "description": "Node type identifier. Always \"Voxelization\" for the Voxelization node." },
        "id":            { "type": "integer", "minimum": 0, "maximum": 255,
                           "description": "Node unique ID." },
        "schemaVersion": { "$ref": "#/$defs/schemaVersion" },
        "executeMode":   { "type": "string", "default": "sync", "enum": ["sync"],
                           "description": "Execution mode for ProcessFrameDescriptor. Voxelization only supports sync — there is no callback-driven async path." },
        "socId":         { "type": "integer",
                           "description": "Target SOC ID. Patched to a const at construction from the QC_TARGET_SOC compile-time macro; the user MUST include this in their static config and the value must match the build target. Drives the SOC-specific narrowing of processorType in allOf below." },
        "logLevel":      { "type": "string", "default": "ERROR",
                           "enum": ["VERBOSE","DEBUG","INFO","WARN","ERROR"],
                           "description": "Log verbosity level." },
        "processorType": { "type": "string", "default": "htp0",
                           "enum": ["htp0","htp1","htp2","htp3","cpu","gpu"],
                           "description": "Base enum is the union of all SOCs' supported processors. The socId==8797 allOf branch below widens this to include htp2/htp3 — see VoxelizationImpl's QC_TARGET_SOC==8797 handling; all other SOCs support only htp0/htp1/cpu/gpu." },
        "coreId":        { "type": "integer", "minimum": 0, "maximum": 3, "default": 0,
                           "description": "DSP core ID, bounded by NSP_CORES_ID_MAX (see FadasSrv.hpp). This bound is not SOC-conditional in code today, so it is uniform across SOCs." },
        "Xsize": { "type": "number", "exclusiveMinimum": 0,
                   "description": "Pillar size in the X direction, in meters." },
        "Ysize": { "type": "number", "exclusiveMinimum": 0,
                   "description": "Pillar size in the Y direction, in meters." },
        "Zsize": { "type": "number", "exclusiveMinimum": 0,
                   "description": "Pillar size in the Z direction, in meters." },
        "Xmin": { "type": "number", "description": "Minimum range value in the X direction." },
        "Ymin": { "type": "number", "description": "Minimum range value in the Y direction." },
        "Zmin": { "type": "number", "description": "Minimum range value in the Z direction." },
        "Xmax": { "type": "number", "description": "Maximum range value in the X direction." },
        "Ymax": { "type": "number", "description": "Maximum range value in the Y direction." },
        "Zmax": { "type": "number", "description": "Maximum range value in the Z direction." },
        "maxPointNum": { "type": "integer", "exclusiveMinimum": 0,
                         "description": "Maximum number of points in the input point cloud." },
        "maxPlrNum": { "type": "integer", "exclusiveMinimum": 0,
                       "description": "Maximum number of point pillars that can be created." },
        "maxPointNumPerPlr": { "type": "integer", "exclusiveMinimum": 0,
                               "description": "Maximum number of points to map to each pillar." },
        "outputFeatureDimNum": { "type": "integer", "exclusiveMinimum": 0,
                                 "description": "Number of features for each point in output point pillars." },
        "inputMode": { "type": "string", "enum": ["xyzr","xyzrt"],
                       "description": "Input point cloud feature layout. xyzr has 4 input features, xyzrt has 5." },
        "inputPcdBufferIds": {
            "type": "array",
            "minItems": 1,
            "items": { "type": "integer", "minimum": 0 },
            "description": "Indices of input pointcloud buffers in QCNodeInit::buffers."
        },
        "outputPlrBufferIds": {
            "type": "array",
            "minItems": 1,
            "items": { "type": "integer", "minimum": 0 },
            "description": "Indices of output pillar buffers in QCNodeInit::buffers."
        },
        "outputFeatureBufferIds": {
            "type": "array",
            "minItems": 1,
            "items": { "type": "integer", "minimum": 0 },
            "description": "Indices of output feature buffers in QCNodeInit::buffers."
        },
        "plrPointsBufferId": { "type": "integer", "minimum": 0,
                               "description": "Index of the buffer for the maximal pillar point number in QCNodeInit::buffers. Required when processorType is gpu." },
        "coordToPlrIdxBufferId": { "type": "integer", "minimum": 0,
                                   "description": "Index of the buffer to store coordinate-to-pillar-point transform indices in QCNodeInit::buffers. Required when processorType is gpu." },
        "globalBufferIdMap": {
            "type": "array",
            "items": {
                "type": "object",
                "required": ["name","id"],
                "additionalProperties": false,
                "properties": {
                    "name": { "$ref": "#/$defs/nonEmptyString",
                              "description": "Logical buffer name." },
                    "id":   { "type": "integer", "minimum": 0,
                              "description": "globalBufferId in QCFrameDescriptorNodeIfs." }
                }
            },
            "description": "Maps logical buffer names to globalBufferIds in QCFrameDescriptorNodeIfs. Optional; if not set, a default mapping is applied (see Voxelization node documentation)."
        },
        "deRegisterAllBuffersWhenStop": { "type": "boolean", "default": false,
                                          "description": "Deregister all buffers from FADAS when Stop() is called." }
    },
    "allOf": [
        {
            "if":   { "properties": { "processorType": { "const": "gpu" } },
                      "required": ["processorType"] },
            "then": { "required": ["plrPointsBufferId","coordToPlrIdxBufferId"] }
        },
        { "if":   { "properties": { "socId": { "const": 8797 } }, "required": ["socId"] },
          "then": { "properties": {
                    "processorType": { "enum": ["htp0","htp1","htp2","htp3","cpu","gpu"] } } } },
        { "if":   { "not": { "properties": { "socId": { "const": 8797 } },
                             "required": ["socId"] } },
          "then": { "properties": {
                    "processorType": { "enum": ["htp0","htp1","cpu","gpu"] } } } }
    ],
    "examples": [
        {
            "schemaVersion":     "1.0.0",
            "type":              "Voxelization",
            "id":                0,
            "socId":             8650,
            "name":              "voxelization",
            "processorType":     "cpu",
            "Xsize": 0.16, "Ysize": 0.16, "Zsize": 4.0,
            "Xmin": 0.0, "Ymin": -39.68, "Zmin": -3.0,
            "Xmax": 69.12, "Ymax": 39.68, "Zmax": 1.0,
            "maxPointNum":         300000,
            "maxPlrNum":           12000,
            "maxPointNumPerPlr":   32,
            "inputMode":           "xyzr",
            "outputFeatureDimNum": 10,
            "outputPlrBufferIds":     [0, 1, 2, 3],
            "outputFeatureBufferIds": [4, 5, 6, 7]
        }
    ]
})json";

static const std::string VOXELIZATION_SCHEMA_VERSION = R"json({
    "type": "string",
    "const": "1.0.0",
    "description": "Config schema version. Fixed at \"1.0.0\" for this node revision."
})json";

static const std::string VOXELIZATION_NON_EMPTY_STRING = R"json({
    "type": "string",
    "minLength": 1,
    "description": "Non-empty string."
})json";

// "config" wrapper — flat sub-tree composition: built from a single Load()
// of one literal (checked status), rather than many individual dotted-path
// Set() calls which give no error signal on failure.
static const std::string VOXELIZATION_CONFIG_WRAPPER = R"json({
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
QCStatus_e VoxelizationConfig::LoadJson( const std::string &json, DataTree &dt )
{
    std::string errors;
    QCStatus_e status = dt.Load( json, errors );
    if ( QC_STATUS_OK != status )
    {
        QC_LOG_ERROR( "VoxelizationConfig::LoadJson failed (status=%d): %s", status,
                      errors.c_str() );
        dt = DataTree();
    }
    return status;
}

QCStatus_e VoxelizationConfig::VerifyStaticConfig( DataTree &dt, std::string &errors )
{
    QCStatus_e ret = QC_STATUS_OK;
    QCStatus_e ret2 = QC_STATUS_OK;

    uint32_t id = dt.Get<uint32_t>( "id", UINT32_MAX );
    if ( UINT32_MAX == id )
    {
        errors += "the id is empty, ";
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    if ( ( QC_STATUS_OK == ret ) && ( dt.Exists( "coreId" ) ) )
    {
        uint32_t coreId = dt.Get<uint32_t>( "coreId", UINT32_MAX );
        if ( NSP_CORES_ID_MAX < coreId )
        {
            errors += "coreId invalid, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        uint32_t maxPointNum = dt.Get<uint32_t>( "maxPointNum", 0 );
        if ( 0 == maxPointNum )
        {
            errors += "the maxPointNum is empty, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        uint32_t maxPlrNum = dt.Get<uint32_t>( "maxPlrNum", 0 );
        if ( 0 == maxPlrNum )
        {
            errors += "the maxPlrNum is empty, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        uint32_t maxPointNumPerPlr = dt.Get<uint32_t>( "maxPointNumPerPlr", 0 );
        if ( 0 == maxPointNumPerPlr )
        {
            errors += "the maxPointNumPerPlr is empty, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        std::string inputMode = dt.Get<std::string>( "inputMode", "" );
        if ( "" == inputMode )
        {
            errors += "the inputMode is empty, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
        else if ( ( inputMode != "xyzr" ) && ( inputMode != "xyzrt" ) )
        {
            errors += "the inputMode is invalid, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
        else
        {
            /* OK */
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        uint32_t outputFeatureDimNum = dt.Get<uint32_t>( "outputFeatureDimNum", 0 );
        if ( 0 == outputFeatureDimNum )
        {
            errors += "the outputFeatureDimNum is empty, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
    }

    if ( dt.Exists( "inputPcdBufferIds" ) )
    {
        std::vector<uint32_t> inputPcdBufferIds =
                dt.Get<uint32_t>( "inputPcdBufferIds", std::vector<uint32_t>{} );
        if ( 0 == inputPcdBufferIds.size() )
        {
            errors += "the inputPcdBufferIds is invalid, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
    }

    if ( dt.Exists( "outputPlrBufferIds" ) )
    {
        std::vector<uint32_t> outputPlrBufferIds =
                dt.Get<uint32_t>( "outputPlrBufferIds", std::vector<uint32_t>{} );
        if ( 0 == outputPlrBufferIds.size() )
        {
            errors += "the outputPlrBufferIds is invalid, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
    }
    else
    {
        errors += "the outputPlrBufferIds is not set, ";
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    if ( dt.Exists( "outputFeatureBufferIds" ) )
    {
        std::vector<uint32_t> outputFeatureBufferIds =
                dt.Get<uint32_t>( "outputFeatureBufferIds", std::vector<uint32_t>{} );
        if ( 0 == outputFeatureBufferIds.size() )
        {
            errors += "the outputFeatureBufferIds is invalid, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
    }
    else
    {
        errors += "the outputFeatureBufferIds is not set, ";
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    if ( QC_STATUS_OK == ret )
    {
        QCProcessorType_e processorType = dt.GetProcessorType( "processorType", QC_PROCESSOR_HTP0 );
        if ( QC_PROCESSOR_MAX == processorType )
        {
            errors += "the processorType is invalid, ";
            ret = QC_STATUS_BAD_ARGUMENTS;
        }
        else if ( QC_PROCESSOR_GPU == processorType )
        {
            if ( false == dt.Exists( "plrPointsBufferId" ) )
            {
                errors += "the plrPointsBufferId is not set, ";
                ret = QC_STATUS_BAD_ARGUMENTS;
            }

            if ( false == dt.Exists( "coordToPlrIdxBufferId" ) )
            {
                errors += "the coordToPlrIdxBufferId is not set, ";
                ret = QC_STATUS_BAD_ARGUMENTS;
            }
        }
        else
        {
            /* OK */
        }
    }

    std::vector<DataTree> globalBufferIdMap;
    ret2 = dt.Get( "globalBufferIdMap", globalBufferIdMap );
    if ( QC_STATUS_OUT_OF_BOUND == ret2 )
    {
        /* OK if not configured */
    }
    else if ( QC_STATUS_OK != ret2 )
    {
        errors += "the globalBufferIdMap is invalid, ";
        ret = ret2;
    }
    else
    {
        uint32_t idx = 0;
        for ( DataTree &gbm : globalBufferIdMap )
        {
            std::string name = gbm.Get<std::string>( "name", "" );
            uint32_t index = gbm.Get<uint32_t>( "id", UINT32_MAX );
            if ( "" == name )
            {
                errors += "the globalIdMap " + std::to_string( idx ) + " name is empty, ";
                ret = QC_STATUS_BAD_ARGUMENTS;
            }

            if ( UINT32_MAX == index )
            {
                errors += "the globalIdMap " + std::to_string( idx ) + " id is empty, ";
                ret = QC_STATUS_BAD_ARGUMENTS;
            }
            idx++;
        }
    }


    float pillarXSize = dt.Get<float>( "Xsize", 0.0f );
    if ( 0.0f == pillarXSize )
    {
        errors += "the pillarXSize is 0, ";
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    float pillarYSize = dt.Get<float>( "Ysize", 0.0f );
    if ( 0.0f == pillarYSize )
    {
        errors += "the pillarYSize is 0, ";
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    float pillarZSize = dt.Get<float>( "Zsize", 0.0f );
    if ( 0.0f == pillarZSize )
    {
        errors += "the pillarZSize is 0, ";
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    return ret;
}

QCStatus_e VoxelizationConfig::ParseStaticConfig( DataTree &dt, std::string &errors )
{
    QCStatus_e ret = QC_STATUS_OK;

    VoxelizationImplConfig_t &config = m_pVoxelImpl->GetConifg();

    ret = VerifyStaticConfig( dt, errors );
    if ( QC_STATUS_OK == ret )
    {
        config.nodeId.name = dt.Get<std::string>( "name", "" );
        config.nodeId.id = dt.Get<uint8_t>( "id", UINT8_MAX );
        config.voxelConfig.processor = dt.GetProcessorType( "processorType", QC_PROCESSOR_HTP0 );
        config.voxelConfig.coreId = dt.Get<uint32_t>( "coreId", 0 );
        config.voxelConfig.pillarXSize = dt.Get<float>( "Xsize", 0.0f );
        config.voxelConfig.pillarYSize = dt.Get<float>( "Ysize", 0.0f );
        config.voxelConfig.pillarZSize = dt.Get<float>( "Zsize", 0.0f );
        config.voxelConfig.minXRange = dt.Get<float>( "Xmin", 0.0f );
        config.voxelConfig.minYRange = dt.Get<float>( "Ymin", 0.0f );
        config.voxelConfig.minZRange = dt.Get<float>( "Zmin", 0.0f );
        config.voxelConfig.maxXRange = dt.Get<float>( "Xmax", 0.0f );
        config.voxelConfig.maxYRange = dt.Get<float>( "Ymax", 0.0f );
        config.voxelConfig.maxZRange = dt.Get<float>( "Zmax", 0.0f );
        config.voxelConfig.maxNumInPts = dt.Get<uint32_t>( "maxPointNum", UINT32_MAX );
        config.voxelConfig.maxNumPlrs = dt.Get<uint32_t>( "maxPlrNum", UINT32_MAX );
        config.voxelConfig.maxNumPtsPerPlr = dt.Get<uint32_t>( "maxPointNumPerPlr", UINT32_MAX );
        config.voxelConfig.numOutFeatureDim = dt.Get<uint32_t>( "outputFeatureDimNum", UINT32_MAX );

        /*inputMode is being verified multiple times and no other mode reaches here
          so validating only for xzyr & xzyrt */
        std::string inputMode = dt.Get<std::string>( "inputMode", "" );
        if ( "xyzr" == inputMode )
        {
            config.voxelConfig.inputMode = VOXELIZATION_INPUT_MODE_XYZR;
            config.voxelConfig.numInFeatureDim = 4;
        }

        if ( "xyzrt" == inputMode )
        {
            config.voxelConfig.inputMode = VOXELIZATION_INPUT_MODE_XYZRT;
            config.voxelConfig.numInFeatureDim = 5;
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        config.inputPcdBufferIds = dt.Get<uint32_t>( "inputPcdBufferIds", std::vector<uint32_t>{} );
        config.outputPlrBufferIds =
                dt.Get<uint32_t>( "outputPlrBufferIds", std::vector<uint32_t>{} );
        config.outputFeatureBufferIds =
                dt.Get<uint32_t>( "outputFeatureBufferIds", std::vector<uint32_t>{} );
        config.plrPointsBufferId = dt.Get<uint32_t>( "plrPointsBufferId", UINT32_MAX );
        config.coordToPlrIdxBufferId = dt.Get<uint32_t>( "coordToPlrIdxBufferId", UINT32_MAX );

        std::vector<DataTree> globalBufferIdMap;
        (void) dt.Get( "globalBufferIdMap", globalBufferIdMap );
        config.globalBufferIdMap.resize( globalBufferIdMap.size() );

        uint32_t idx = 0;
        for ( DataTree &gbm : globalBufferIdMap )
        {
            config.globalBufferIdMap[idx].name = gbm.Get<std::string>( "name", "" );
            config.globalBufferIdMap[idx].globalBufferId = gbm.Get<uint32_t>( "id", UINT32_MAX );
            idx++;
        }

        config.bDeRegisterAllBuffersWhenStop =
                dt.Get<bool>( "deRegisterAllBuffersWhenStop", false );

        config.executeMode = QC_EXECUTE_MODE_SYNC;
        config.processor = config.voxelConfig.processor;
        // Voxelization addresses a single DSP core/queue regardless of
        // processor type — unlike a CPU-thread-pool design, there is no
        // per-core worker list here, so coreIds is always a single entry.
        config.coreIds = { config.voxelConfig.coreId };

        // "coords" output shape/type depends on inputMode and must match
        // exactly what ProcessFrameDescriptor validates at runtime
        // (VoxelizationImpl.cpp): xyzr emits one float32 coordinate per
        // pillar with VOXELIZATION_PILLAR_COORDS_DIM (4) components; xyzrt
        // instead emits a 2-component int32 pillar grid-index pair, so the
        // tensor is rebuilt with a different type and width below.
        Memory::TensorProps_t coordsTensorProps( QC_TENSOR_TYPE_FLOAT_32,
                                                 { config.voxelConfig.maxNumPlrs,
                                                   VOXELIZATION_PILLAR_COORDS_DIM } );
        if ( VOXELIZATION_INPUT_MODE_XYZRT == config.voxelConfig.inputMode )
        {
            coordsTensorProps = Memory::TensorProps_t( QC_TENSOR_TYPE_INT_32,
                                                       { config.voxelConfig.maxNumPlrs, 2U } );
        }

        // Single tensor input: the raw point cloud, laid out as
        // [maxNumInPts, numInFeatureDim] where numInFeatureDim (4 for xyzr,
        // 5 for xyzrt) was already derived above from inputMode.
        config.inputs = { { "pointCloud", QC_BUFFER_TYPE_TENSOR,
                            Memory::TensorProps_t( QC_TENSOR_TYPE_FLOAT_32,
                                                   { config.voxelConfig.maxNumInPts,
                                                     config.voxelConfig.numInFeatureDim } ) } };
        // Two tensor outputs per pillar: "coords" (built above, mode-
        // dependent) and "features" — the gathered per-point feature data
        // for each pillar, [maxNumPlrs, maxNumPtsPerPlr, numOutFeatureDim].
        config.outputs = {
            { "coords", QC_BUFFER_TYPE_TENSOR, coordsTensorProps },
            { "features", QC_BUFFER_TYPE_TENSOR,
              Memory::TensorProps_t( QC_TENSOR_TYPE_FLOAT_32,
                                     { config.voxelConfig.maxNumPlrs,
                                       config.voxelConfig.maxNumPtsPerPlr,
                                       config.voxelConfig.numOutFeatureDim } ) },
        };
    }

    return ret;
}

QCStatus_e VoxelizationConfig::VerifyAndSet( const std::string config, std::string &errors )
{
    QCStatus_e ret = QC_STATUS_OK;
    DataTree dt;

    ret = NodeConfigBase::VerifyAndSet( config, errors );
    if ( QC_STATUS_OK == ret )
    {
        ret = m_dataTree.Get( "static", dt );
    }

    if ( QC_STATUS_OK == ret )
    {
        ret = ParseStaticConfig( dt, errors );
    }

    return ret;
}

// Serializes one QCBufferDescriptorInfo_t into the buffer-descriptor shape
// used by buffers.inputs/outputs. Voxelization only ever populates the
// tensor variant (see ParseStaticConfig above), so only that is handled.
static DataTree ConvertBufferDescriptorInfoToJson( const QCBufferDescriptorInfo_t &info )
{
    DataTree entry;

    entry.Set<std::string>( "name", info.name );
    entry.Set<std::string>( "bufferType", "tensor" );

    const Memory::TensorProps_t *pProps = std::get_if<Memory::TensorProps_t>( &info.bufProps );
    if ( nullptr != pProps )
    {
        entry.SetTensorType( "tensorProps.tensorType", pProps->tensorType );
        std::vector<uint32_t> dims( pProps->dims, pProps->dims + pProps->numDims );
        entry.Set<uint32_t>( "tensorProps.dims", dims );
        entry.Set<uint32_t>( "tensorProps.numDims", pProps->numDims );
    }

    return entry;
}

// Build the node's {name, id} mapping from logical buffer name to
// globalBufferId in NodeFrameDescriptor. Inputs come first (id=0..n-1),
// outputs follow (id=n..n+m-1), matching the ordering ParseStaticConfig
// uses when it builds config.inputs/config.outputs above.
static std::vector<DataTree>
BuildBufferIdMap( const std::vector<QCBufferDescriptorInfo_t> &inputs,
                  const std::vector<QCBufferDescriptorInfo_t> &outputs )
{
    std::vector<DataTree> result;
    uint32_t globalId = 0;

    for ( auto &info : inputs )
    {
        DataTree entry;
        entry.Set<std::string>( "name", info.name );
        entry.Set<uint32_t>( "id", globalId++ );
        result.push_back( entry );
    }

    for ( auto &info : outputs )
    {
        DataTree entry;
        entry.Set<std::string>( "name", info.name );
        entry.Set<uint32_t>( "id", globalId++ );
        result.push_back( entry );
    }

    return result;
}

QCStatus_e VoxelizationConfig::GetOptions( std::string &options )
{
    QCStatus_e status = QC_STATUS_OK;

    if ( false == m_bSchemaLoaded )
    {
        DataTree staticSchema;
        DataTree schemaVersion;
        DataTree nonEmptyString;
        DataTree configWrapper;
        QCStatus_e loadStatus = QC_STATUS_OK;

        loadStatus = LoadJson( VOXELIZATION_STATIC_CONFIG_SCHEMA, staticSchema );
        if ( QC_STATUS_OK == loadStatus )
        {
            loadStatus = LoadJson( VOXELIZATION_SCHEMA_VERSION, schemaVersion );
        }
        if ( QC_STATUS_OK == loadStatus )
        {
            loadStatus = LoadJson( VOXELIZATION_NON_EMPTY_STRING, nonEmptyString );
        }
        if ( QC_STATUS_OK == loadStatus )
        {
            loadStatus = LoadJson( VOXELIZATION_CONFIG_WRAPPER, configWrapper );
        }

        if ( QC_STATUS_OK != loadStatus )
        {
            QC_ERROR( "VoxelizationConfig: failed to parse one of the file-scope schema "
                      "literals; m_options remains empty." );
            status = loadStatus;
        }
        else
        {
            // Discriminator: pin properties.socId.const to the build's
            // QC_TARGET_SOC. The schema body itself carries SOC-narrowing
            // rules for every SOC we know about (in allOf); this const
            // pins which branch's `if` actually fires for instances
            // validated against this build's schema.
            staticSchema.Set<uint32_t>( "properties.socId.const", QC_TARGET_SOC );

            // configWrapper is self-contained: carries its own $defs so the
            // user can copy `config` and paste into JEdison standalone.
            // Composed as one flat subtree (checked via LoadJson's status
            // above) rather than many individual dotted-path Set() calls.
            configWrapper.Set( "$defs.staticConfig", staticSchema );
            configWrapper.Set( "$defs.schemaVersion", schemaVersion );
            configWrapper.Set( "$defs.nonEmptyString", nonEmptyString );

            m_optionsTree.Set<uint32_t>( "version", QCNODE_VOXELIZATION_VERSION );
            m_optionsTree.Set( "config", configWrapper );

            // buffers / bufferIdMap — empty placeholders until the block
            // below (populated unconditionally since Voxelization has no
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

    // buffers / bufferIdMap — built from config.inputs/config.outputs on
    // VoxelizationImplConfig_t, which ParseStaticConfig fully populates the
    // moment VerifyAndSet() succeeds. Building this list is cheap (plain
    // vector iteration over already-parsed config), so it is recomputed on
    // every GetOptions() call rather than cached behind a one-shot "built"
    // flag. m_pVoxelImpl is only null in unit tests that construct
    // VoxelizationConfig standalone without ever calling VerifyAndSet().
    if ( ( true == m_bSchemaLoaded ) && ( nullptr != m_pVoxelImpl ) )
    {
        const QCNodeConfigBase_t &config = m_pVoxelImpl->GetConifg();

        std::vector<DataTree> inputBufs;
        std::vector<DataTree> outputBufs;
        for ( auto &info : config.inputs )
        {
            inputBufs.push_back( ConvertBufferDescriptorInfoToJson( info ) );
        }
        for ( auto &info : config.outputs )
        {
            outputBufs.push_back( ConvertBufferDescriptorInfoToJson( info ) );
        }
        m_optionsTree.Set( "buffers.inputs", inputBufs );
        m_optionsTree.Set( "buffers.outputs", outputBufs );

        std::vector<DataTree> globalMap = BuildBufferIdMap( config.inputs, config.outputs );
        m_optionsTree.Set( "bufferIdMap", globalMap );

        m_options = m_optionsTree.Dump();
    }

    options = m_options;
    return status;
}

const QCNodeConfigBase_t &VoxelizationConfig::Get()
{
    return m_pVoxelImpl->GetConifg();
}

}   // namespace Node
}   // namespace QC
