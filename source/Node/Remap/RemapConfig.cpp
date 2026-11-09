// Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
// SPDX-License-Identifier: BSD-3-Clause-Clear

#include "QC/Infras/Memory/UtilsBase.hpp"
#include "QC/Node/Remap.hpp"
#include "RemapImpl.hpp"
#include <unistd.h>

// JSON Schema (Draft 2020-12) bodies, embedded as raw strings.
// The full GetOptions() output structure:
//   version   — QCNODE_REMAP_VERSION packed integer (compile-time)
//   config    — self-contained Draft 2020-12 schema with $defs so the user
//               can paste `config` into JEdison standalone.
//
// Design notes:
//   - config.$defs carries staticConfig, schemaVersion, nonEmptyString.
//   - config.properties.static.$ref → "#/$defs/staticConfig"
//   - Per-SOC constraints (processorType enum, coreId bounds) expressed via
//     allOf if/then branches keyed on socId.
//   - Building a valid "inputs" entry is not independent of the rest of the
//     config: each input's inputFormat is only legal for certain
//     outputFormat/processorType/bEnableNormalize combinations, so a caller
//     must pick inputFormat only after the output side is already decided.
//     The 12 allOf if/then branches below narrow inputs[].inputFormat.enum
//     accordingly, keyed on processorType (cpu, gpu, and htp0-3 as one dsp
//     group) x outputFormat x bEnableNormalize. Transcribed directly from
//     docs/remap.md section 4.3 (Supported pipelines table).
//   - Remap has no dynamic config — VerifyAndSet only looks up "static"
//     (a "dynamic"-only config falls through to QC_STATUS_OUT_OF_BOUND, see
//     VerifyAndSet below) — so only staticConfig is defined here.
//   - "type", "schemaVersion" and "socId" are declared required/const for
//     schema consumers but are NOT independently enforced by
//     VerifyStaticConfig below — these are schema-only discriminators, not
//     fields VerifyAndSet rejects a config for omitting or mismatching.
//   - RSub/RMul/RAdd/.../BAdd and mapXBufferId/mapYBufferId are NOT declared
//     required even when bEnableNormalize/bEnableUndistortion is true —
//     ParseStaticConfig silently defaults any of them that are missing
//     (sub=0/mul=1/add=0, i.e. a no-op normalize; UINT32_MAX for the map
//     buffer ids) rather than rejecting the config, matching docs/remap.md's
//     Required:false for all of these fields. The two groups differ past
//     that point, though: a missing normalize param is genuinely harmless
//     (no-op), but a missing/UINT32_MAX map buffer id is not — with
//     bEnableUndistortion true, RemapImpl::Initialize bounds-checks
//     mapXBufferId/mapYBufferId against buffers.size() before indexing and
//     fails with BAD_ARGUMENTS rather than omission being silently fine.

static const std::string REMAP_STATIC_CONFIG_SCHEMA = R"json({
    "type": "object",
    "title": "Remap Static Config",
    "required": ["schemaVersion", "type", "name", "id", "socId"],
    "additionalProperties": false,
    "properties": {
        "name":          { "type": "string", "minLength": 1,
                           "description": "Node unique name. Required by NodeConfigBase::VerifyAndSet (not by this node's own VerifyStaticConfig) to initialise the logger on the first call." },
        "type":          { "type": "string", "const": "Remap",
                           "description": "Node type identifier. Always \"Remap\" for the Remap node." },
        "id":            { "type": "integer", "minimum": 0, "maximum": 255,
                           "description": "Node unique ID." },
        "schemaVersion": { "$ref": "#/$defs/schemaVersion" },
        "socId":         { "type": "integer",
                           "description": "Target SOC ID. Patched to a const at construction from the QC_TARGET_SOC compile-time macro; the user MUST include this in their static config and the value must match the build target. Drives the SOC-specific narrowing rules in allOf below (processorType enum, coreId bounds)." },
        "logLevel":      { "type": "string", "default": "ERROR",
                           "enum": ["VERBOSE","DEBUG","INFO","WARN","ERROR"],
                           "description": "Log verbosity level." },
        "executeMode":   { "type": "string", "default": "sync",
                           "enum": ["sync"],
                           "description": "Execution mode for ProcessFrameDescriptor. Remap always runs synchronously today — ParseStaticConfig hardcodes QC_EXECUTE_MODE_SYNC and there is no callback-driven async path." },
        "processorType": { "type": "string", "default": "htp0",
                           "enum": ["cpu","gpu","htp0","htp1","htp2","htp3"],
                           "description": "Base enum is the union of all SOCs' supported processors. Per-SOC allOf branches narrow this to the actually-valid subset for the active build — htp2/htp3 are only accepted when socId is 8797 (see FadasSrv::Init / FadasRemap.cpp)." },
        "coreId":        { "type": "integer", "minimum": 0, "maximum": 3, "default": 0,
                           "description": "DSP core ID. Base bound is the loosest case (0..3, matching socId==8797's htp0 NSP multi-core addressing — see FadasSrv::Init). Per-SOC/per-processor allOf branches below only narrow from here, down to 0 for every other socId and for cpu/gpu/htp1/htp2/htp3 (which have no multi-core addressing)." },
        "outputWidth":   { "type": "integer", "minimum": 1, "default": 1024,
                           "description": "Output image width in pixels." },
        "outputHeight":  { "type": "integer", "minimum": 1, "default": 1024,
                           "description": "Output image height in pixels." },
        "outputFormat":  { "type": "string", "enum": ["rgb","bgr"], "default": "rgb",
                           "description": "Output pixel format." },
        "bEnableUndistortion": { "type": "boolean", "default": false,
                                 "description": "Enable geometric undistortion using pre-baked X/Y float maps. When true, each input entry must resolve to a valid mapXBufferId/mapYBufferId; ParseStaticConfig defaults a missing one to UINT32_MAX rather than rejecting the config, but RemapImpl::Initialize then fails with BAD_ARGUMENTS for that input (invalid/out-of-range buffer id, or id >= buffers.size())." },
        "bEnableNormalize":    { "type": "boolean", "default": false,
                                 "description": "Enable per-channel linear normalisation: out = (in - sub) * mul + add. RSub/RMul/RAdd/GSub/GMul/GAdd/BSub/BMul/BAdd are optional even when this is true; ParseStaticConfig defaults any missing one to sub=0/mul=1/add=0 (a no-op) rather than rejecting the config." },
        "RSub": { "type": "number", "description": "R-channel subtract value. Optional; defaults to 0.0 when omitted." },
        "RMul": { "type": "number", "description": "R-channel multiply value. Optional; defaults to 1.0 when omitted." },
        "RAdd": { "type": "number", "description": "R-channel add value. Optional; defaults to 0.0 when omitted." },
        "GSub": { "type": "number", "description": "G-channel subtract value. Optional; defaults to 0.0 when omitted." },
        "GMul": { "type": "number", "description": "G-channel multiply value. Optional; defaults to 1.0 when omitted." },
        "GAdd": { "type": "number", "description": "G-channel add value. Optional; defaults to 0.0 when omitted." },
        "BSub": { "type": "number", "description": "B-channel subtract value. Optional; defaults to 0.0 when omitted." },
        "BMul": { "type": "number", "description": "B-channel multiply value. Optional; defaults to 1.0 when omitted." },
        "BAdd": { "type": "number", "description": "B-channel add value. Optional; defaults to 0.0 when omitted." },
        "cpuThreadsAffinity": {
            "type": "array",
            "minItems": 1,
            "items": { "type": "integer", "minimum": 0 },
            "description": "CPU core affinity list for CPU-processor remap workers. Required when processorType is cpu. All values must be non-negative online CPU core IDs (e.g. [12,13,14,15] on SA8797 Linux)."
        },
        "inputs": {
            "type": "array",
            "minItems": 1,
            "maxItems": 32,
            "description": "Per-input image configuration. Length must equal numOfInputs; maximum is QC_MAX_INPUTS (32).",
            "items": {
                "type": "object",
                "required": ["inputWidth","inputHeight","inputFormat",
                             "mapWidth","mapHeight",
                             "roiX","roiY","roiWidth","roiHeight"],
                "additionalProperties": false,
                "properties": {
                    "inputWidth":   { "type": "integer", "minimum": 1,
                                      "description": "Input image width in pixels." },
                    "inputHeight":  { "type": "integer", "minimum": 1,
                                      "description": "Input image height in pixels." },
                    "inputFormat":  { "type": "string",
                                      "enum": ["rgb","uyvy","nv12","nv12_ubwc"],
                                      "description": "Input pixel format." },
                    "mapWidth":     { "type": "integer", "minimum": 1,
                                      "description": "Remap map width (= output ROI width)." },
                    "mapHeight":    { "type": "integer", "minimum": 1,
                                      "description": "Remap map height (= output ROI height)." },
                    "roiX":         { "type": "integer", "minimum": 0,
                                      "description": "ROI upper-left X in the output coordinate system." },
                    "roiY":         { "type": "integer", "minimum": 0,
                                      "description": "ROI upper-left Y in the output coordinate system." },
                    "roiWidth":     { "type": "integer", "minimum": 1,
                                      "description": "ROI width. Must equal mapWidth." },
                    "roiHeight":    { "type": "integer", "minimum": 1,
                                      "description": "ROI height. Must equal mapHeight." },
                    "mapXBufferId": { "type": "integer",
                                      "anyOf": [ { "minimum": 0, "maximum": 65535 },
                                                 { "const": 4294967295 } ],
                                      "description": "Buffer ID for the X-direction float32 map. Schema-optional (ParseStaticConfig defaults a missing field to 4294967295/UINT32_MAX rather than rejecting the config) — but if omitted while bEnableUndistortion is true, RemapImpl::Initialize fails with BAD_ARGUMENTS for that input, since UINT32_MAX is always out of range for buffers[]. Not optional in practice when undistortion is enabled." },
                    "mapYBufferId": { "type": "integer",
                                      "anyOf": [ { "minimum": 0, "maximum": 65535 },
                                                 { "const": 4294967295 } ],
                                      "description": "Buffer ID for the Y-direction float32 map. Schema-optional (ParseStaticConfig defaults a missing field to 4294967295/UINT32_MAX rather than rejecting the config) — but if omitted while bEnableUndistortion is true, RemapImpl::Initialize fails with BAD_ARGUMENTS for that input, since UINT32_MAX is always out of range for buffers[]. Not optional in practice when undistortion is enabled." }
                }
            }
        },
        "bufferIds": {
            "type": "array",
            "items": { "type": "integer", "minimum": 0, "maximum": 65535 },
            "uniqueItems": true,
            "description": "Buffer IDs pre-registered to this node at Initialize() time. Opaque indices into QCNodeInit_t.buffers."
        },
        "deRegisterAllBuffersWhenStop": { "type": "boolean", "default": false,
                                          "description": "Deregister all buffers from FADAS when Stop() is called." },
        "noPadding": { "type": "boolean", "default": false,
                       "description": "Requests the output image buffer without stride/scanline padding. Passed through to Memory::UtilsBase::SetImagePropsFromImageBasicProp; outputFormat is always rgb/bgr (packed), which that call always accepts regardless of this flag, so it currently has no observable effect on Remap's output buffer layout." }
    },
    "allOf": [
        {
            "if":   { "properties": { "processorType": { "const": "cpu" } },
                      "required": ["processorType"] },
            "then": { "required": ["cpuThreadsAffinity"] }
        },

        { "if":   { "properties": { "processorType": { "const": "cpu" },
                                    "outputFormat":  { "const": "rgb" },
                                    "bEnableNormalize": { "const": true } },
                    "required": ["processorType","outputFormat","bEnableNormalize"] },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": ["uyvy","nv12"] } } } } },
                    "description": "Pipeline support matrix (this allOf branch and the 11 that follow): constrains which inputFormat values are legal for each entry in \"inputs\" given the processorType/outputFormat/bEnableNormalize already chosen for this config — build inputs[] entries using only the inputFormat values the matching branch here allows for those output settings. Transcribed directly from docs/remap.md section 4.3 (Supported pipelines table)." } },
        { "if":   { "properties": { "processorType": { "const": "cpu" },
                                    "outputFormat":  { "const": "rgb" } },
                    "required": ["processorType","outputFormat"],
                    "not": { "properties": { "bEnableNormalize": { "const": true } },
                             "required": ["bEnableNormalize"] } },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": ["uyvy","rgb","nv12"] } } } } } } },
        { "if":   { "properties": { "processorType": { "const": "cpu" },
                                    "outputFormat":  { "const": "bgr" },
                                    "bEnableNormalize": { "const": true } },
                    "required": ["processorType","outputFormat","bEnableNormalize"] },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": [],
                                     "description": "No inputFormat supports cpu + bgr + normalize per docs/remap.md — deliberately empty, not an omission." } } } } } } },
        { "if":   { "properties": { "processorType": { "const": "cpu" },
                                    "outputFormat":  { "const": "bgr" } },
                    "required": ["processorType","outputFormat"],
                    "not": { "properties": { "bEnableNormalize": { "const": true } },
                             "required": ["bEnableNormalize"] } },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": [],
                                     "description": "docs/remap.md lists no inputFormat as cpu+bgr-supported (UYVY->BGR and NV12_UBWC->BGR are both CPU=N) — deliberately empty, not an omission." } } } } } } },

        { "if":   { "properties": { "processorType": { "const": "gpu" },
                                    "outputFormat":  { "const": "rgb" },
                                    "bEnableNormalize": { "const": true } },
                    "required": ["processorType","outputFormat","bEnableNormalize"] },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": ["uyvy","nv12"] } } } } } } },
        { "if":   { "properties": { "processorType": { "const": "gpu" },
                                    "outputFormat":  { "const": "rgb" } },
                    "required": ["processorType","outputFormat"],
                    "not": { "properties": { "bEnableNormalize": { "const": true } },
                             "required": ["bEnableNormalize"] } },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": ["uyvy","rgb","nv12"] } } } } } } },
        { "if":   { "properties": { "processorType": { "const": "gpu" },
                                    "outputFormat":  { "const": "bgr" },
                                    "bEnableNormalize": { "const": true } },
                    "required": ["processorType","outputFormat","bEnableNormalize"] },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": [],
                                     "description": "No inputFormat supports gpu + bgr + normalize per docs/remap.md — deliberately empty, not an omission." } } } } } } },
        { "if":   { "properties": { "processorType": { "const": "gpu" },
                                    "outputFormat":  { "const": "bgr" } },
                    "required": ["processorType","outputFormat"],
                    "not": { "properties": { "bEnableNormalize": { "const": true } },
                             "required": ["bEnableNormalize"] } },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": ["uyvy","nv12","nv12_ubwc"] } } } } } } },

        { "if":   { "properties": { "processorType": { "enum": ["htp0","htp1","htp2","htp3"] },
                                    "outputFormat":  { "const": "rgb" },
                                    "bEnableNormalize": { "const": true } },
                    "required": ["processorType","outputFormat","bEnableNormalize"] },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": ["uyvy"] } } } } } } },
        { "if":   { "properties": { "processorType": { "enum": ["htp0","htp1","htp2","htp3"] },
                                    "outputFormat":  { "const": "rgb" } },
                    "required": ["processorType","outputFormat"],
                    "not": { "properties": { "bEnableNormalize": { "const": true } },
                             "required": ["bEnableNormalize"] } },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": ["uyvy","rgb"] } } } } } } },
        { "if":   { "properties": { "processorType": { "enum": ["htp0","htp1","htp2","htp3"] },
                                    "outputFormat":  { "const": "bgr" },
                                    "bEnableNormalize": { "const": true } },
                    "required": ["processorType","outputFormat","bEnableNormalize"] },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": [],
                                     "description": "No inputFormat supports dsp + bgr + normalize per docs/remap.md — deliberately empty, not an omission." } } } } } } },
        { "if":   { "properties": { "processorType": { "enum": ["htp0","htp1","htp2","htp3"] },
                                    "outputFormat":  { "const": "bgr" } },
                    "required": ["processorType","outputFormat"],
                    "not": { "properties": { "bEnableNormalize": { "const": true } },
                             "required": ["bEnableNormalize"] } },
          "then": { "properties": { "inputs": { "items": { "properties": {
                    "inputFormat": { "enum": ["uyvy","nv12"] } } } } } } },

        { "if":   { "properties": { "socId": { "const": 8797 } }, "required": ["socId"] },
          "then": { "properties": {
                    "processorType": { "enum": ["cpu","gpu","htp0","htp1","htp2","htp3"] },
                    "coreId":        { "maximum": 3 } } } },
        { "if":   { "not": { "properties": { "socId": { "const": 8797 } },
                             "required": ["socId"] } },
          "then": { "properties": {
                    "processorType": { "enum": ["cpu","gpu","htp0","htp1"] },
                    "coreId":        { "maximum": 0 } } } },

        {
            "if":   { "properties": { "processorType": { "enum": ["cpu","gpu"] } },
                      "required": ["processorType"] },
            "then": { "properties": { "coreId": { "maximum": 0 } } }
        },
        {
            "if":   { "properties": { "processorType": { "enum": ["htp1","htp2","htp3"] } },
                      "required": ["processorType"] },
            "then": { "properties": { "coreId": { "maximum": 0 } } }
        }
    ],
    "examples": [
        {
            "schemaVersion":   "1.0.0",
            "type":            "Remap",
            "id":              0,
            "socId":           8797,
            "name":            "remap_cam0",
            "processorType":   "htp0",
            "coreId":          0,
            "outputWidth":     1152,
            "outputHeight":    800,
            "outputFormat":    "bgr",
            "bEnableUndistortion": false,
            "bEnableNormalize":    false,
            "inputs": [
                {
                    "inputWidth":  1920, "inputHeight": 1024,
                    "inputFormat": "nv12",
                    "mapWidth":    1152, "mapHeight":   800,
                    "roiX": 0, "roiY": 0, "roiWidth": 1152, "roiHeight": 800
                }
            ]
        }
    ]
})json";

static const std::string REMAP_SCHEMA_VERSION = R"json({
    "type": "string",
    "const": "1.0.0",
    "description": "Config schema version. Fixed at \"1.0.0\" for this node revision."
})json";

static const std::string REMAP_NON_EMPTY_STRING = R"json({
    "type": "string",
    "minLength": 1,
    "description": "Non-empty string."
})json";


namespace QC
{
namespace Node
{

QCStatus_e RemapConfig::VerifyStaticConfig( DataTree &dt, std::string &errors )
{
    QCStatus_e status = QC_STATUS_OK;
    QCStatus_e status2;
    std::string name = dt.Get<std::string>( "name", "" );
    if ( "" == name )
    {
        errors += "the name is empty, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    uint32_t id = dt.Get<uint32_t>( "id", UINT32_MAX );
    if ( UINT32_MAX == id )
    {
        errors += "the id is empty, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    QCProcessorType_e processorType = dt.GetProcessorType( "processorType", QC_PROCESSOR_HTP0 );
    if ( QC_PROCESSOR_MAX == processorType )
    {
        errors += "the processorType is invalid, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    /* cpuThreadsAffinity is mandatory for CPU processor — no silent fallback.
     * The FADAS SDK uses its own CPU enumeration internally; if any requested
     * core is offline, FadasRemap_CreateWorkers() returns nullptr. */
    if ( QC_PROCESSOR_CPU == processorType )
    {
        if ( !dt.Exists( "cpuThreadsAffinity" ) )
        {
            errors += "cpuThreadsAffinity is required when processorType is cpu "
                      "(provide a list of online CPU core IDs, e.g. [12,13,14,15]), ";
            status = QC_STATUS_BAD_ARGUMENTS;
        }
    }

    if ( dt.Exists( "bufferIds" ) )
    {
        std::vector<uint32_t> bufferIds = dt.Get<uint32_t>( "bufferIds", std::vector<uint32_t>{} );
        if ( 0 == bufferIds.size() )
        {
            errors += "the bufferIds is invalid, ";
            status = QC_STATUS_BAD_ARGUMENTS;
        }
    }

    std::vector<DataTree> inputDts;
    (void) dt.Get( "inputs", inputDts );
    m_numOfInputs = inputDts.size();
    if ( QC_MAX_INPUTS < m_numOfInputs )
    {
        errors += "inputs number invalid, ";
        status = QC_STATUS_BAD_ARGUMENTS;
    }

    if ( dt.Exists( "coreId" ) )
    {
        uint32_t coreId = dt.Get<uint32_t>( "coreId", UINT32_MAX );
        if ( NSP_CORES_ID_MAX < coreId )
        {
            errors += "coreId invalid, ";
            status = QC_STATUS_BAD_ARGUMENTS;
        }
    }

    /* Validate cpuThreadsAffinity: all core IDs must be non-negative integers */
    if ( dt.Exists( "cpuThreadsAffinity" ) )
    {
        std::vector<int32_t> affinity =
                dt.Get<int32_t>( "cpuThreadsAffinity", std::vector<int32_t>{} );
        for ( int32_t coreId : affinity )
        {
            if ( coreId < 0 )
            {
                errors += "cpuThreadsAffinity contains invalid (negative) core ID, ";
                status = QC_STATUS_BAD_ARGUMENTS;
                break;
            }
        }
    }

    std::vector<DataTree> globalBufferIdMap;
    status2 = dt.Get( "globalBufferIdMap", globalBufferIdMap );
    if ( QC_STATUS_OUT_OF_BOUND == status2 )
    {
        /* OK if not configured */
    }
    else if ( QC_STATUS_OK != status2 )
    {
        errors += "the globalBufferIdMap is invalid, ";
        status = status2;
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
                status = QC_STATUS_BAD_ARGUMENTS;
            }

            if ( UINT32_MAX == index )
            {
                errors += "the globalIdMap " + std::to_string( idx ) + " id is empty, ";
                status = QC_STATUS_BAD_ARGUMENTS;
            }
            idx++;
        }
    }

    return status;
}

QCStatus_e RemapConfig::ParseStaticConfig( DataTree &dt, std::string &errors )
{
    QCStatus_e status = QC_STATUS_OK;

    RemapImplConfig_t &config = m_pRemapImpl->GetConifg();
    status = VerifyStaticConfig( dt, errors );
    if ( QC_STATUS_OK == status )
    {
        config.nodeId.name = dt.Get<std::string>( "name", "" );
        config.nodeId.id = dt.Get<uint8_t>( "id", UINT8_MAX );

        config.params.numOfInputs = m_numOfInputs;
        config.params.processor = dt.GetProcessorType( "processorType", QC_PROCESSOR_HTP0 );
        config.params.coreId = dt.Get<uint32_t>( "coreId", 0 );
        config.params.outputWidth = dt.Get<uint32_t>( "outputWidth", 1024 );
        config.params.outputHeight = dt.Get<uint32_t>( "outputHeight", 1024 );
        config.params.outputFormat = dt.GetImageFormat( "outputFormat", QC_IMAGE_FORMAT_RGB888 );
        config.params.bEnableUndistortion = dt.Get<bool>( "bEnableUndistortion", false );
        config.params.bEnableNormalize = dt.Get<bool>( "bEnableNormalize", false );
        if ( true == config.params.bEnableNormalize )
        {
            config.params.normlzR.sub = dt.Get<float>( "RSub", 0.0f );
            config.params.normlzR.mul = dt.Get<float>( "RMul", 1.0f );
            config.params.normlzR.add = dt.Get<float>( "RAdd", 0.0f );
            config.params.normlzG.sub = dt.Get<float>( "GSub", 0.0f );
            config.params.normlzG.mul = dt.Get<float>( "GMul", 1.0f );
            config.params.normlzG.add = dt.Get<float>( "GAdd", 0.0f );
            config.params.normlzB.sub = dt.Get<float>( "BSub", 0.0f );
            config.params.normlzB.mul = dt.Get<float>( "BMul", 1.0f );
            config.params.normlzB.add = dt.Get<float>( "BAdd", 0.0f );
        }

        std::vector<DataTree> inputDts;
        (void) dt.Get( "inputs", inputDts );
        uint32_t inputId = 0;
        for ( DataTree &idt : inputDts )
        {
            config.params.inputConfigs[inputId].inputWidth =
                    idt.Get<uint32_t>( "inputWidth", 1024 );
            config.params.inputConfigs[inputId].inputHeight =
                    idt.Get<uint32_t>( "inputHeight", 1024 );
            config.params.inputConfigs[inputId].inputFormat =
                    idt.GetImageFormat( "inputFormat", QC_IMAGE_FORMAT_NV12 );
            config.params.inputConfigs[inputId].mapWidth = idt.Get<uint32_t>( "mapWidth", 1024 );
            config.params.inputConfigs[inputId].mapHeight = idt.Get<uint32_t>( "mapHeight", 1024 );
            config.params.inputConfigs[inputId].ROI.x = idt.Get<uint32_t>( "roiX", 0 );
            config.params.inputConfigs[inputId].ROI.y = idt.Get<uint32_t>( "roiY", 0 );
            config.params.inputConfigs[inputId].ROI.width = idt.Get<uint32_t>( "roiWidth", 0 );
            config.params.inputConfigs[inputId].ROI.height = idt.Get<uint32_t>( "roiHeight", 0 );

            if ( true == config.params.bEnableUndistortion )
            {
                config.params.inputConfigs[inputId].remapTable.mapXBufferId =
                        idt.Get<uint32_t>( "mapXBufferId", UINT32_MAX );
                config.params.inputConfigs[inputId].remapTable.mapYBufferId =
                        idt.Get<uint32_t>( "mapYBufferId", UINT32_MAX );
            }

            inputId++;
        }

        config.bufferIds = dt.Get<uint32_t>( "bufferIds", std::vector<uint32_t>{} );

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

        config.params.cpuThreadsAffinity =
                dt.Get<int32_t>( "cpuThreadsAffinity", std::vector<int32_t>{} );

        config.executeMode = QC_EXECUTE_MODE_SYNC;
        config.processor = config.params.processor;
        if ( QC_PROCESSOR_CPU == config.params.processor )
        {
            config.coreIds.assign( config.params.cpuThreadsAffinity.begin(),
                                   config.params.cpuThreadsAffinity.end() );
        }
        else
        {
            config.coreIds = { config.params.coreId };
        }
        config.inputs.clear();
        config.outputs.clear();
        config.inputs.reserve( config.params.numOfInputs );
        for ( uint32_t i = 0U; i < config.params.numOfInputs; ++i )
        {
            const Remap_InputConfig_t &inputConfig = config.params.inputConfigs[i];
            config.inputs.push_back(
                    { "input" + std::to_string( i ), QC_BUFFER_TYPE_IMAGE,
                      Memory::ImageBasicProps_t( inputConfig.inputWidth, inputConfig.inputHeight,
                                                 inputConfig.inputFormat ) } );
        }
        Memory::ImageBasicProps_t outputBasicProps(
                config.params.numOfInputs, config.params.outputWidth, config.params.outputHeight,
                config.params.outputFormat, QC_MEMORY_ALLOCATOR_DMA_GPU );
        Memory::ImageProps_t outputProps;
        const bool noPadding = dt.Get<bool>( "noPadding", false );
        Memory::UtilsBase memoryUtils;
        status = memoryUtils.SetImagePropsFromImageBasicProp( outputBasicProps, outputProps,
                                                              noPadding, true );
        if ( QC_STATUS_OK != status )
        {
            if ( noPadding )
            {
                errors += "no padding is not supported for remap output format, ";
            }
            else
            {
                errors += "failed to derive remap output buffer properties, ";
            }
            return status;
        }
        config.outputs.push_back( { "output", QC_BUFFER_TYPE_IMAGE, std::move( outputProps ) } );
    }
    else
    {
        QC_ERROR( "VerifyStaticConfig failed!" );
    }

    return status;
}

QCStatus_e RemapConfig::VerifyAndSet( const std::string config, std::string &errors )
{
    QCStatus_e status = QC_STATUS_OK;

    status = NodeConfigBase::VerifyAndSet( config, errors );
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
            QC_ERROR( "Remap only support static config" );
        }
    }

    return status;
}

// ---- LoadJson helper: parses a schema literal into a DataTree, logging and
// resetting to empty on failure so callers never see partial data. File-local
// (not a RemapConfig member) since it is only ever used by GetOptions() below
// to parse the file-scope schema literals. ----
static QCStatus_e LoadJson( const std::string &json, DataTree &dt )
{
    std::string errors;
    QCStatus_e status = dt.Load( json, errors );
    if ( QC_STATUS_OK != status )
    {
        QC_LOG_ERROR( "RemapConfig::LoadJson failed (status=%d): %s", status, errors.c_str() );
        dt = DataTree();
    }
    return status;
}

// Serializes one QCBufferDescriptorInfo_t into the buffer-descriptor shape
// used by buffers.inputs/outputs. Remap only ever populates the image
// variants (ImageBasicProps_t for inputs, ImageProps_t for outputs; see
// ParseStaticConfig above), so only those are handled.
static DataTree ConvertBufferDescriptorInfoToJson( const QCBufferDescriptorInfo_t &info )
{
    DataTree entry;

    entry.Set<std::string>( "name", info.name );
    entry.Set<std::string>( "bufferType", QC_BUFFER_TYPE_IMAGE == info.bufferType ? "image" : "" );

    const Memory::ImageBasicProps_t *pProps =
            std::get_if<Memory::ImageBasicProps_t>( &info.bufProps );
    const Memory::ImageProps_t *pFullProps = std::get_if<Memory::ImageProps_t>( &info.bufProps );

    if ( nullptr != pProps )
    {
        entry.SetImageFormat( "imageProps.format", pProps->format );
        entry.Set<uint32_t>( "imageProps.width", pProps->width );
        entry.Set<uint32_t>( "imageProps.height", pProps->height );
    }
    else if ( nullptr != pFullProps )
    {
        entry.SetImageFormat( "imageProps.format", pFullProps->format );
        entry.Set<uint32_t>( "imageProps.width", pFullProps->width );
        entry.Set<uint32_t>( "imageProps.height", pFullProps->height );

        const uint32_t numPlanes = pFullProps->numPlanes;
        std::vector<uint32_t> stride( pFullProps->stride, pFullProps->stride + numPlanes );
        std::vector<uint32_t> actualHeight( pFullProps->actualHeight,
                                            pFullProps->actualHeight + numPlanes );
        std::vector<uint32_t> planeBufSize( pFullProps->planeBufSize,
                                            pFullProps->planeBufSize + numPlanes );
        entry.Set<uint32_t>( "imageProps.numPlanes", numPlanes );
        entry.Set<uint32_t>( "imageProps.stride", stride );
        entry.Set<uint32_t>( "imageProps.actualHeight", actualHeight );
        entry.Set<uint32_t>( "imageProps.planeBufSize", planeBufSize );
    }

    return entry;
}

// Build the node's {name, id} mapping from logical buffer name to
// globalBufferId in NodeFrameDescriptor. Inputs come first (id=0..n-1),
// output(s) follow (id=n..n+m-1), matching the ordering ParseStaticConfig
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

QCStatus_e RemapConfig::GetOptions( std::string &options )
{
    // Build the self-describing schema once and cache it.
    // Gated by m_bSchemaLoaded so subsequent calls skip the JSON parsing.
    // If any LoadJson fails (malformed schema literal), log and return the
    // (empty) m_options; the flag stays false so a future call can retry.
    if ( false == m_bSchemaLoaded )
    {
        DataTree staticSchema;
        DataTree schemaVersion;
        DataTree nonEmptyString;
        QCStatus_e loadStatus = QC_STATUS_OK;

        loadStatus = LoadJson( REMAP_STATIC_CONFIG_SCHEMA, staticSchema );
        if ( QC_STATUS_OK == loadStatus )
        {
            loadStatus = LoadJson( REMAP_SCHEMA_VERSION, schemaVersion );
        }
        if ( QC_STATUS_OK == loadStatus )
        {
            loadStatus = LoadJson( REMAP_NON_EMPTY_STRING, nonEmptyString );
        }
        if ( QC_STATUS_OK != loadStatus )
        {
            QC_ERROR( "RemapConfig: failed to parse one of the file-scope schema "
                      "literals; m_options remains empty." );
            return loadStatus;
        }

        // Discriminator: pin properties.socId.const to the build's
        // QC_TARGET_SOC. The schema body itself carries SOC-narrowing
        // rules for every SOC we know about (in allOf); this const
        // pins which branch's `if` actually fires for instances
        // validated against this build's schema.
        staticSchema.Set<uint32_t>( "properties.socId.const", QC_TARGET_SOC );

        // version — packed QCNODE_REMAP_VERSION integer (compile-time)
        m_optionsTree.Set<uint32_t>( "version", QCNODE_REMAP_VERSION );

        // config — self-contained Draft 2020-12 schema. Carries its own
        // $defs so the user can copy `config` and paste into JEdison
        // standalone without dragging anything else along.
        m_optionsTree.Set<std::string>( "config.$schema",
                                        "https://json-schema.org/draft/2020-12/schema" );
        m_optionsTree.Set<std::string>( "config.type", "object" );
        std::vector<std::string> configRequired = { "static" };
        m_optionsTree.Set( "config.required", configRequired );
        m_optionsTree.Set<std::string>( "config.properties.static.$ref", "#/$defs/staticConfig" );
        m_optionsTree.Set<bool>( "config.additionalProperties", false );

        m_optionsTree.Set( "config.$defs.staticConfig", staticSchema );
        m_optionsTree.Set( "config.$defs.schemaVersion", schemaVersion );
        m_optionsTree.Set( "config.$defs.nonEmptyString", nonEmptyString );

        m_bSchemaLoaded = true;
    }

    // buffers / bufferIdMap — built from config.inputs/config.outputs on
    // RemapImplConfig_t, which ParseStaticConfig fully populates (one entry
    // per configured input, one "output") the moment VerifyAndSet() succeeds.
    // Building this list is cheap (plain vector iteration over already-parsed
    // config, no additional work), so it is recomputed on every GetOptions()
    // call rather than cached, which keeps it correct whether GetOptions() is
    // called before or after Initialize().
    // m_pRemapImpl is only null in unit tests that construct RemapConfig
    // standalone without ever calling VerifyAndSet(); guard against that
    // rather than dereferencing through Get().
    std::vector<DataTree> inputBufs;
    std::vector<DataTree> outputBufs;
    std::vector<DataTree> globalMap;
    if ( nullptr != m_pRemapImpl )
    {
        const RemapImplConfig_t &config = m_pRemapImpl->GetConifg();
        for ( auto &info : config.inputs )
        {
            inputBufs.push_back( ConvertBufferDescriptorInfoToJson( info ) );
        }
        for ( auto &info : config.outputs )
        {
            outputBufs.push_back( ConvertBufferDescriptorInfoToJson( info ) );
        }
        globalMap = BuildBufferIdMap( config.inputs, config.outputs );
    }
    m_optionsTree.Set( "buffers.inputs", inputBufs );
    m_optionsTree.Set( "buffers.outputs", outputBufs );
    m_optionsTree.Set( "bufferIdMap", globalMap );

    m_options = m_optionsTree.Dump();

    options = m_options;
    return QC_STATUS_OK;
}

const QCNodeConfigBase_t &RemapConfig::Get()
{
    return m_pRemapImpl->GetConifg();
}

void RemapConfig::Reset()
{
    if ( nullptr != m_pRemapImpl )
    {
        RemapImplConfig_t &config = m_pRemapImpl->GetConifg();
        config.inputs.clear();
        config.outputs.clear();
    }
}

}   // namespace Node
}   // namespace QC
