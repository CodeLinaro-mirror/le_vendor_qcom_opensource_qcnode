// Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
// SPDX-License-Identifier: BSD-3-Clause-Clear
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <variant>
#include <mutex>
#include <stdio.h>
#include <string>
#include <thread>

#include "QC/Node/QNN.hpp"
#include "QC/sample/BufferManager.hpp"
#include "accuracy.hpp"
#include "md5_utils.hpp"
#include "gtest/gtest.h"
#if defined( __QNXNTO__ )
#include <pmem.h>
#else
extern "C" int rpcmem_to_dmabuf_fd( void *po );
#endif
#include <rpcmem.h>

#define QNNIMPL_FRIEND_CLASS() friend class QnnImplTest
#include "QnnImpl.hpp"

#include "QnnLog.h"
#include "QnnTypeMacros.hpp"

#include "MockCLib.hpp"

#include "Mock/QnnAddModelMock.hpp"
#include "Mock/QnnInterfaceMock.hpp"
#include "Mock/QnnSystemInterfaceMock.hpp"

namespace QC
{
namespace Node
{

class QnnImplTest
{
public:
    QnnImplTest( QCNodeID_t &nodeId, Logger &logger ) : qnn( nodeId, logger ) {}

    QnnImplConfig_t &GetConfig() { return qnn.GetConfig(); }

    QnnImplMonitorConfig_t &GetMonitorConfig() { return qnn.GetMonitorConfig(); }

    QCStatus_e Initialize( QCNodeEventCallBack_t callback,
                           std::vector<std::reference_wrapper<QCBufferDescriptorBase>> &buffers )
    {
        return qnn.Initialize( callback, buffers );
    }

    QCStatus_e Start() { return qnn.Start(); }

    QCStatus_e ProcessFrameDescriptor( QCFrameDescriptorNodeIfs &frameDesc )
    {
        return qnn.ProcessFrameDescriptor( frameDesc );
    }

    QCStatus_e Stop() { return qnn.Stop(); }

    QCStatus_e DeInitialize() { return qnn.DeInitialize(); }

    QCStatus_e EnablePerf() { return qnn.EnablePerf(); }

    QCStatus_e GetPerf( Qnn_Perf_t &perf ) { return qnn.GetPerf( perf ); }

    QCStatus_e DisablePerf() { return qnn.DisablePerf(); }

    QCObjectState_e GetState() { return qnn.GetState(); }

    QCStatus_e GetInputTensors( std::vector<Qnn_Tensor_t> &inputTensors )
    {
        return qnn.GetInputTensors( inputTensors );
    }

    QCStatus_e GetOutputTensors( std::vector<Qnn_Tensor_t> &outputTensors )
    {
        return qnn.GetOutputTensors( outputTensors );
    }

    QCTensorType_e SwitchFromQnnDataType( Qnn_DataType_t dataType )
    {
        return qnn.SwitchFromQnnDataType( dataType );
    }

    Qnn_DataType_t SwitchToQnnDataType( QCTensorType_e tensorType )
    {
        return qnn.SwitchToQnnDataType( tensorType );
    }

    QnnLog_Level_t GetQnnLogLevel( Logger_Level_e level ) { return qnn.GetQnnLogLevel( level ); }

    uint32_t GetQnnDeviceId( QCProcessorType_e processorType )
    {
        return qnn.GetQnnDeviceId( processorType );
    }

    QCStatus_e LoadOpPackages( std::vector<Qnn_UdoPackage_t> &udoPackages )
    {
        return qnn.LoadOpPackages( udoPackages );
    }

    QCStatus_e CreateFromModelSo( std::string modelFile )
    {
        return qnn.CreateFromModelSo( modelFile );
    }

    QCStatus_e CreateFromBinaryBuffer( QCBufferDescriptorBase &bufDesc )
    {
        return qnn.CreateFromBinaryBuffer( bufDesc );
    }

    QCStatus_e CreateFromBinaryFile( std::string modelFile )
    {
        return qnn.CreateFromBinaryFile( modelFile );
    }

    QCStatus_e SetupGlobalBufferIdMap() { return qnn.SetupGlobalBufferIdMap(); }

    QCStatus_e ExtractProfilingEvent( QnnProfile_EventId_t profileEventId, Qnn_Perf_t &perf,
                                      bool &bPerfDataValid )
    {
        return qnn.ExtractProfilingEvent( profileEventId, perf, bPerfDataValid );
    }

    QCStatus_e RemoteRegisterBuf( const TensorDescriptor_t &tensorDesc, int &fd )
    {
        return qnn.RemoteRegisterBuf( tensorDesc, fd );
    }

    QCStatus_e RegisterBufferToHTP( const TensorDescriptor_t &tensorDesc,
                                    Qnn_MemHandle_t &memHandle )
    {
        return qnn.RegisterBufferToHTP( tensorDesc, memHandle );
    }

    QCStatus_e GetMemHandle( const TensorDescriptor_t &tensorDesc, Qnn_MemHandle_t &memHandle )
    {
        return qnn.GetMemHandle( tensorDesc, memHandle );
    }

    QCStatus_e RegisterTensor( const TensorDescriptor_t &tensorDesc )
    {
        return qnn.RegisterTensor( tensorDesc );
    }

    QCStatus_e ValidateTensor( const TensorDescriptor_t &tensorDesc, const Qnn_Tensor_t &tensor )
    {
        return qnn.ValidateTensor( tensorDesc, tensor );
    }

    void RemoteDeRegisterBuf( void *pData, size_t size ) { qnn.RemoteDeRegisterBuf( pData, size ); }

    QCStatus_e DeRegisterAllBuffers() { return qnn.DeRegisterAllBuffers(); }

    QCStatus_e Destroy() { return qnn.Destroy(); }

    QCStatus_e GetQnnFunctionPointers( std::string backendPath, std::string modelPath,
                                       bool loadModelLib )
    {
        return qnn.GetQnnFunctionPointers( backendPath, modelPath, loadModelLib );
    }

    QCStatus_e GetQnnSystemFunctionPointers( std::string systemLibraryPath )
    {
        return qnn.GetQnnSystemFunctionPointers( systemLibraryPath );
    }

    QCStatus_e DeepCopyQnnTensorInfo( Qnn_Tensor_t *dst, const Qnn_Tensor_t *src )
    {
        return qnn.DeepCopyQnnTensorInfo( dst, src );
    }

    QCStatus_e CopyTensorsInfo( const Qnn_Tensor_t *tensorsInfoSrc, Qnn_Tensor_t *&tensorWrappers,
                                uint32_t tensorsCount )
    {
        return qnn.CopyTensorsInfo( tensorsInfoSrc, tensorWrappers, tensorsCount );
    }

    QCStatus_e CopyGraphsInfo( const QnnSystemContext_GraphInfo_t *graphsInput,
                               const uint32_t numGraphs,
                               qnn_wrapper_api::GraphInfo_t **&graphsInfo )
    {
        return qnn.CopyGraphsInfo( graphsInput, numGraphs, graphsInfo );
    }

    QCStatus_e CopyGraphsInfoV1( const QnnSystemContext_GraphInfoV1_t *graphInfoSrc,
                                 qnn_wrapper_api::GraphInfo_t *graphInfoDst )
    {
        return qnn.CopyGraphsInfoV1( graphInfoSrc, graphInfoDst );
    }

    QCStatus_e CopyGraphsInfoV3( const QnnSystemContext_GraphInfoV3_t *graphInfoSrc,
                                 qnn_wrapper_api::GraphInfo_t *graphInfoDst )
    {
        return qnn.CopyGraphsInfoV3( graphInfoSrc, graphInfoDst );
    }

    QCStatus_e CopyMetadataToGraphsInfo( const QnnSystemContext_BinaryInfo_t *binaryInfo,
                                         qnn_wrapper_api::GraphInfo_t **&graphsInfo,
                                         uint32_t &graphsCount )
    {
        return qnn.CopyMetadataToGraphsInfo( binaryInfo, graphsInfo, graphsCount );
    }

    void FreeQnnTensor( Qnn_Tensor_t &tensor ) { qnn.FreeQnnTensor( tensor ); }

    void FreeQnnTensors( Qnn_Tensor_t *&tensors, uint32_t numTensors )
    {
        qnn.FreeQnnTensors( tensors, numTensors );
    }

    QCStatus_e FreeGraphsInfo( qnn_wrapper_api::GraphInfoPtr_t **graphsInfo, uint32_t numGraphs )
    {
        return qnn.FreeGraphsInfo( graphsInfo, numGraphs );
    }

    QCStatus_e SetHtpPerformanceMode() { return qnn.SetHtpPerformanceMode(); }

    bool IsHtpProcessor() { return qnn.IsHtpProcessor(); }

    QCStatus_e SetPerformanceMode() { return qnn.SetPerformanceMode(); }

    static void QnnLog_Callback( const char *fmt, QnnLog_Level_t logLevel, uint64_t timestamp,
                                 va_list args )
    {
        return QnnImpl::QnnLog_Callback( fmt, logLevel, timestamp, args );
    }
    static size_t memscpy( void *dst, size_t dstSize, const void *src, size_t copySize )
    {
        return QnnImpl::memscpy( dst, dstSize, src, copySize );
    }

    static void QnnNotifyFn( void *pNotifyParam, Qnn_NotifyStatus_t notifyStatus )
    {
        QnnImpl::QnnNotifyFn( pNotifyParam, notifyStatus );
    }
    void QnnNotifyFn( QnnImpl::NotifyParam_t &notifyParam, Qnn_NotifyStatus_t notifyStatus )
    {
        qnn.QnnNotifyFn( notifyParam, notifyStatus );
    }

    static void QnnEventCallBack( const QCNodeEventInfo_t &info ) {}

#if defined( QC_TARGET_SOC ) && ( QC_TARGET_SOC == 8797 )
    QCStatus_e GetFastRpcDomainId( uint32_t coreId, int &domainId )
    {
        return qnn.GetFastRpcDomainId( coreId, domainId );
    }
#endif

public:
    QnnImpl::NotifyParam_t m_notifyParam;
    QnnImpl qnn;
    QnnImpl::NotifyParam_t m_notifyParamH;
};
}   // namespace Node
}   // namespace QC


using namespace QC;
using namespace QC::Node;
using namespace QC::test::utils;
using namespace QC::Memory;
using namespace QC::sample;

static QCFrameDescriptorNodeIfs *s_frameDesc;
static std::condition_variable s_condVar;
static uint64_t s_counter = 0;

static void *LoadRaw( std::string path, size_t &size )
{
    void *pOut = nullptr;
    FILE *pFile = fopen( path.c_str(), "rb" );

    if ( nullptr != pFile )
    {
        fseek( pFile, 0, SEEK_END );
        size = ftell( pFile );
        fseek( pFile, 0, SEEK_SET );
        pOut = malloc( size );
        if ( nullptr != pOut )
        {
            auto readSize = fread( pOut, 1, size, pFile );
            (void) readSize;
        }
        fclose( pFile );
        printf( "load raw %s %d\n", path.c_str(), (int) size );
    }
    else
    {
        printf( "no raw file %s\n", path.c_str() );
    }

    return pOut;
}

static void Qnn_EventCallback( const QCNodeEventInfo_t &info )
{
    if ( QC_STATUS_OK == info.status )
    {
        s_counter++;
        s_frameDesc = &info.frameDesc;
        s_condVar.notify_one();
    }
    else
    {
        s_counter = 0xdeadbeef;
        s_condVar.notify_one();
    }
}

QCStatus_e ConvertDtToProps( DataTree &dt, TensorProps_t &props )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::vector<uint32_t> dims = dt.Get<uint32_t>( "dims", std::vector<uint32_t>( {} ) );

    if ( dims.size() <= QC_NUM_TENSOR_DIMS )
    {
        props.numDims = dims.size();
        std::copy( dims.begin(), dims.end(), props.dims );
    }
    else
    {
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    props.tensorType = dt.GetTensorType( "type", QC_TENSOR_TYPE_MAX );
    if ( QC_TENSOR_TYPE_MAX == props.tensorType )
    {
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    return ret;
}

class QnnTest : public ::testing::Test
{
protected:
    void SetUp() override {}

    void SetLogLevel( std::string level ) { dt.Set<std::string>( "static.logLevel", level ); }

    void SetupConfig( std::string name, std::string loadType, std::string modelPath,
                      std::string processorType, std::string type = "QNN", uint32_t id = 0,
                      std::string perfProfile = "default", std::string priority = "normal" )
    {
        dt = DataTree();
        dt.Set<std::string>( "static.name", name );
        dt.Set<uint32_t>( "static.id", id );
        dt.Set<std::string>( "static.loadType", loadType );
        dt.Set<std::string>( "static.modelPath", modelPath );
        dt.Set<std::string>( "static.processorType", processorType );
        dt.Set<std::string>( "static.type", type );
        dt.Set<std::string>( "static.perfProfile", perfProfile );
        dt.Set<std::string>( "static.priority", priority );

        config.buffers.clear();
        config.callback = nullptr;

        if ( "buffer" == loadType )
        {
            dt.Set<uint32_t>( "static.contextBufferId", 0 );
            FILE *pFile = fopen( modelPath.c_str(), "rb" );
            ASSERT_NE( pFile, nullptr );
            fseek( pFile, 0, SEEK_END );
            bufferSize = ftell( pFile );
            fseek( pFile, 0, SEEK_SET );
            buffer = std::shared_ptr<uint8_t>( new uint8_t[bufferSize] );
            auto readSize = fread( buffer.get(), 1, bufferSize, pFile );
            ASSERT_EQ( readSize, bufferSize );
            fclose( pFile );
            (void) ctxBufDesc.name.Assign( modelPath.c_str() );
            ctxBufDesc.pBuf = buffer.get();
            ctxBufDesc.size = bufferSize;
            config.buffers.push_back( ctxBufDesc );
        }

        if ( globalBufferNames.size() > 0 )
        {
            std::vector<DataTree> globalBufferMaps;
            for ( size_t i = 0; i < globalBufferNames.size(); i++ )
            {
                DataTree gbm;
                gbm.Set<std::string>( "name", globalBufferNames[i] );
                gbm.Set<uint32_t>( "id", globalBufferIds[i] );
                globalBufferMaps.push_back( gbm );

                if ( globalBufferIds[i] > bufferDescNum )
                {
                    bufferDescNum = globalBufferIds[i] + 1;
                }
            }
            dt.Set( "static.globalBufferIdMap", globalBufferMaps );
        }

        config.config = dt.Dump();
    }

    void Initialize( std::string name, std::string loadType, std::string modelPath,
                     std::string processorType, std::string type = "QNN", uint32_t id = 0,
                     std::string perfProfile = "default", std::string priority = "normal" )
    {
        SetupConfig( name, loadType, modelPath, processorType, type, id, perfProfile, priority );
        ret = qnn.Initialize( config );
    }

    void Init( std::string name, std::string loadType, std::string modelPath,
               std::string processorType, std::string type = "QNN", uint32_t id = 0,
               std::string perfProfile = "default", std::string priority = "normal" )
    {
        Initialize( name, loadType, modelPath, processorType, type, id, perfProfile, priority );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }

    void AllocateBuffers()
    {
        QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
        std::string options;
        ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );
        // printf( "options: %s\n", options.c_str() );
        DataTree optionsDt;

        std::vector<DataTree> inputDts;
        std::vector<DataTree> outputDts;
        ret = optionsDt.Load( options, errors );
        ASSERT_EQ( QC_STATUS_OK, ret );

        ret = optionsDt.Get( "model.inputs", inputDts );
        ASSERT_EQ( QC_STATUS_OK, ret );
        ret = optionsDt.Get( "model.outputs", outputDts );
        ASSERT_EQ( QC_STATUS_OK, ret );

        if ( 0 == bufferDescNum )
        {
            bufferDescNum = inputDts.size() + outputDts.size() + 1;
        }

        pFrameDesc = new NodeFrameDescriptor( bufferDescNum );
        uint32_t globalIdx = 0;
        inputs.reserve( inputDts.size() );
        for ( auto &inDt : inputDts )
        {
            TensorProps_t props;
            ret = ConvertDtToProps( inDt, props );
            ASSERT_EQ( QC_STATUS_OK, ret );
            TensorDescriptor_t tensorDesc;
            ret = bufMgr.Allocate( props, tensorDesc );
            ASSERT_EQ( QC_STATUS_OK, ret );
            inputs.push_back( tensorDesc );
            if ( globalBufferIds.size() > 0 )
            {
                uint32_t globalIdxCfg = globalBufferIds[globalIdx];
                ret = pFrameDesc->SetBuffer( globalIdxCfg, inputs.back() );
            }
            else
            {
                ret = pFrameDesc->SetBuffer( globalIdx, inputs.back() );
            }
            ASSERT_EQ( QC_STATUS_OK, ret );
            globalIdx++;
        }
        outputs.reserve( outputDts.size() );
        for ( auto &outDt : outputDts )
        {
            TensorProps_t props;
            ret = ConvertDtToProps( outDt, props );
            ASSERT_EQ( QC_STATUS_OK, ret );
            TensorDescriptor_t tensorDesc;
            ret = bufMgr.Allocate( props, tensorDesc );
            ASSERT_EQ( QC_STATUS_OK, ret );
            outputs.push_back( tensorDesc );
            if ( globalBufferIds.size() > 0 )
            {
                uint32_t globalIdxCfg = globalBufferIds[globalIdx];
                ret = pFrameDesc->SetBuffer( globalIdxCfg, outputs.back() );
            }
            else
            {
                ret = pFrameDesc->SetBuffer( globalIdx, outputs.back() );
            }
            ASSERT_EQ( QC_STATUS_OK, ret );
            globalIdx++;
        }
    }

    void Start()
    {
        ret = qnn.Start();
        ASSERT_EQ( QC_STATUS_OK, ret );
    }

    void Execute()
    {
        ret = qnn.ProcessFrameDescriptor( *pFrameDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }

    void Stop()
    {
        ret = qnn.Stop();
        ASSERT_EQ( QC_STATUS_OK, ret );
    }

    void Deinit()
    {
        ret = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_OK, ret );

        bufferDescNum = 0;
        globalBufferNames.clear();
        globalBufferIds.clear();
    }

    void TearDown() override
    {
        (void) qnn.Stop();
        (void) qnn.DeInitialize();
        if ( nullptr != pFrameDesc )
        {
            delete pFrameDesc;
            pFrameDesc = nullptr;
        }

        for ( size_t i = 0; i < inputs.size(); ++i )
        {
            ret = bufMgr.Free( inputs[i] );
            ASSERT_EQ( QC_STATUS_OK, ret );
        }
        inputs.clear();
        for ( size_t i = 0; i < outputs.size(); ++i )
        {
            ret = bufMgr.Free( outputs[i] );
            ASSERT_EQ( QC_STATUS_OK, ret );
        }
        outputs.clear();
    }

    Qnn qnn;
    QCNodeInit_t config;
    BufferManager bufMgr = BufferManager( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    std::string errors;
    QCStatus_e ret = QC_STATUS_OK;
    DataTree dt;

    std::vector<TensorDescriptor_t> inputs;
    std::vector<TensorDescriptor_t> outputs;
    NodeFrameDescriptor *pFrameDesc = nullptr;

    /* use to load from context buffer */
    std::shared_ptr<uint8_t> buffer = nullptr;
    uint64_t bufferSize{ 0 };
    QCBufferDescriptorBase_t ctxBufDesc;

    std::vector<uint32_t> globalBufferIds;
    std::vector<std::string> globalBufferNames;
    uint32_t bufferDescNum = 0;
};

TEST_F( QnnTest, SANITY_General )
{
    Init( "SANITY", "binary", "data/centernet/program.bin", "htp0" );
    AllocateBuffers();
    Start();
    Execute();
    Stop();
    Deinit();

#if ( QC_TARGET_SOC == 8650 )
    Init( "SANITY_HTP1", "binary", "data/centernet/program.bin", "htp1" );
    AllocateBuffers();
    Start();
    Execute();
    Stop();
    Deinit();
#endif
}

TEST_F( QnnTest, CreateModelFromBuffer )
{
    Init( "MODEL_FROM_BUF", "buffer", "data/centernet/program.bin", "htp0" );
    AllocateBuffers();
    Start();
    Execute();
    Stop();
    Deinit();

    // buffer is null
    ctxBufDesc.pBuf = nullptr;
    ctxBufDesc.size = bufferSize;
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

    // buffer size is 0
    ctxBufDesc.pBuf = buffer.get();
    ctxBufDesc.size = 0;
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

    // buffer size is incorrect
    ctxBufDesc.pBuf = buffer.get();
    ctxBufDesc.size = 8;
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_FAIL, ret );
}

TEST_F( QnnTest, Perf )
{
    Init( "PERF", "binary", "data/centernet/program.bin", "htp0" );
    AllocateBuffers();

    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    DataTree dtp;
    dtp.Set<bool>( "dynamic.enablePerf", true );
    ret = cfgIfs.VerifyAndSet( dtp.Dump(), errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = cfgIfs.VerifyAndSet( dtp.Dump(), errors );
    ASSERT_EQ( QC_STATUS_ALREADY, ret );

    Start();

    Qnn_Perf_t perf = { 0, 0, 0, 0 };
    QCNodeMonitoringIfs &monitorIfs = qnn.GetMonitoringIfs();
    uint32_t size = sizeof( perf );
    ret = monitorIfs.Place( &perf, size );
    ASSERT_EQ( QC_STATUS_OUT_OF_BOUND, ret );

    Execute();

    uint32_t size0 = 0u;
    ret = monitorIfs.Place( &perf, size0 );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

    ret = monitorIfs.Place( &perf, size );
    ASSERT_EQ( QC_STATUS_OK, ret );

    printf( "perf(us): QNN=%" PRIu64 " RPC=%" PRIu64 " QNN ACC=%" PRIu64 " ACC=%" PRIu64 "\n",
            perf.entireExecTime, perf.rpcExecTimeCPU, perf.rpcExecTimeHTP, perf.rpcExecTimeAcc );

    dtp.Set<bool>( "dynamic.enablePerf", false );
    ret = cfgIfs.VerifyAndSet( dtp.Dump(), errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = cfgIfs.VerifyAndSet( dtp.Dump(), errors );
    ASSERT_EQ( QC_STATUS_BAD_STATE, ret );

    Execute();

    ret = monitorIfs.Place( &perf, size );
    ASSERT_EQ( QC_STATUS_OUT_OF_BOUND, ret );

    Stop();
    Deinit();
}

TEST_F( QnnTest, GetOptions )
{
    // Verifies the pre-init schema emission: GetOptions() must return the
    // full Draft 2020-12 schema (config wrapper + $defs + capability +
    // empty buffers + version) immediately, without requiring a model to
    // be loaded. The post-init behaviour (model.inputs/outputs and
    // populated buffers) is exercised indirectly by every other test that
    // calls AllocateBuffers() after Init().
    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string opts;
    ASSERT_EQ( QC_STATUS_BAD_STATE, cfgIfs.GetOptions( opts ) );
    DataTree dt;
    ret = dt.Load( opts, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    // version
    ASSERT_TRUE( dt.Exists( "version" ) );
    EXPECT_EQ( static_cast<uint32_t>( QCNODE_QNN_VERSION ), dt.Get<uint32_t>( "version", 0 ) );

    // config wrapper — small object schema with $refs into config.$defs
    ASSERT_TRUE( dt.Exists( "config" ) );
    EXPECT_EQ( "object", dt.Get<std::string>( "config.type", "" ) );
    EXPECT_EQ( "#/$defs/staticConfig", dt.Get<std::string>( "config.properties.static.$ref", "" ) );
    EXPECT_EQ( "#/$defs/dynamicConfig",
               dt.Get<std::string>( "config.properties.dynamic.$ref", "" ) );
    EXPECT_FALSE( dt.Get<bool>( "config.additionalProperties", true ) );

    // config.$defs.staticConfig — schema body with const type "QNN" and
    // a $ref to the shared schemaVersion def. The schemaVersion def itself
    // (with const "2.0.0") is checked separately below.
    ASSERT_TRUE( dt.Exists( "config.$defs.staticConfig" ) );
    EXPECT_EQ( "QNN Static Config", dt.Get<std::string>( "config.$defs.staticConfig.title", "" ) );
    EXPECT_EQ(
            "#/$defs/schemaVersion",
            dt.Get<std::string>( "config.$defs.staticConfig.properties.schemaVersion.$ref", "" ) );
    EXPECT_EQ( "QNN",
               dt.Get<std::string>( "config.$defs.staticConfig.properties.type.const", "" ) );
    // Default executeMode is "sync" — callers without a callback in
    // QCNodeInit_t get blocking behaviour without overriding anything.
    EXPECT_EQ( "sync", dt.Get<std::string>(
                               "config.$defs.staticConfig.properties.executeMode.default", "" ) );

    // SOC discriminator: properties.socId.const is patched to QC_TARGET_SOC
    // at construction. The allOf array carries SOC-narrowing branches; the
    // branch whose `if.properties.socId.const` matches the build's SOC is
    // the one that actually fires at validation time.
    EXPECT_EQ( static_cast<uint32_t>( QC_TARGET_SOC ),
               dt.Get<uint32_t>( "config.$defs.staticConfig.properties.socId.const", 0U ) );

    // The SOC narrowing rules live in the allOf array — find the branch
    // whose `if.properties.socId.const` matches the build SOC, then verify
    // its `then.properties.processorType.enum` and `coreIds` bounds match
    // what the implementation declares for this SOC.
    std::vector<DataTree> allOf;
    ret = dt.Get( "config.$defs.staticConfig.allOf", allOf );
    ASSERT_EQ( QC_STATUS_OK, ret );
    EXPECT_GE( allOf.size(), 4u );   // 3 loadType branches + ≥1 SOC branch

    bool foundSocBranch = false;
    for ( auto &branch : allOf )
    {
        if ( false == branch.Exists( "if.properties.socId.const" ) )
        {
            continue;
        }
        uint32_t branchSoc = branch.Get<uint32_t>( "if.properties.socId.const", UINT32_MAX );
        if ( branchSoc != static_cast<uint32_t>( QC_TARGET_SOC ) )
        {
            continue;
        }
        foundSocBranch = true;

        // The build SOC's branch must declare a narrower processorType
        // enum and concrete coreIds bounds.
        EXPECT_TRUE( branch.Exists( "then.properties.processorType.enum" ) );
        EXPECT_TRUE( branch.Exists( "then.properties.coreIds.items.maximum" ) );
        EXPECT_TRUE( branch.Exists( "then.properties.coreIds.maxItems" ) );

#if ( QC_TARGET_SOC == 8650 )
        constexpr uint32_t kExpectedCoreMax = 0U;
        constexpr uint32_t kExpectedCoreCount = 1U;
        std::vector<std::string> kExpectedProcs = { "cpu", "gpu", "htp0", "htp1" };
#elif ( QC_TARGET_SOC == 8797 )
        constexpr uint32_t kExpectedCoreMax = 3U;
        constexpr uint32_t kExpectedCoreCount = 4U;
        std::vector<std::string> kExpectedProcs = { "cpu", "gpu", "htp0", "htp1", "htp2", "htp3" };
#elif ( QC_TARGET_SOC == 8787 )
        constexpr uint32_t kExpectedCoreMax = 0U;
        constexpr uint32_t kExpectedCoreCount = 1U;
        std::vector<std::string> kExpectedProcs = { "cpu", "gpu", "htp0", "htp1" };
#else
        constexpr uint32_t kExpectedCoreMax = 0U;
        constexpr uint32_t kExpectedCoreCount = 1U;
        std::vector<std::string> kExpectedProcs = { "cpu", "gpu" };
#endif
        EXPECT_EQ( kExpectedCoreMax,
                   branch.Get<uint32_t>( "then.properties.coreIds.items.maximum", 0U ) );
        EXPECT_EQ( kExpectedCoreCount,
                   branch.Get<uint32_t>( "then.properties.coreIds.maxItems", 0U ) );
        std::vector<std::string> actualProcs = branch.Get<std::string>(
                "then.properties.processorType.enum", std::vector<std::string>{} );
        EXPECT_EQ( kExpectedProcs, actualProcs );
        break;
    }
    EXPECT_TRUE( foundSocBranch ) << "No allOf branch matched QC_TARGET_SOC = " << QC_TARGET_SOC;

    // contextBufferId / bufferIds use uint16 max (65535) as their upper
    // bound — they are opaque indices into QCNodeInit_t.buffers, not
    // HW-bounded core/device IDs, so a wide range is appropriate.
    EXPECT_EQ( 65535U,
               dt.Get<uint32_t>( "config.$defs.staticConfig.properties.contextBufferId.maximum",
                                 0U ) );
    EXPECT_EQ( 65535U,
               dt.Get<uint32_t>( "config.$defs.staticConfig.properties.bufferIds.items.maximum",
                                 0U ) );
    EXPECT_EQ( 65535U,
               dt.Get<uint32_t>( "config.$defs.staticConfig.properties.bufferIds.maxItems", 0U ) );

    // config.$defs.dynamicConfig — also $refs the shared schemaVersion def.
    ASSERT_TRUE( dt.Exists( "config.$defs.dynamicConfig" ) );
    EXPECT_EQ(
            "#/$defs/schemaVersion",
            dt.Get<std::string>( "config.$defs.dynamicConfig.properties.schemaVersion.$ref", "" ) );

    // config.$defs.schemaVersion — single source of truth for the version
    // const. Both static and dynamic point here via $ref.
    ASSERT_TRUE( dt.Exists( "config.$defs.schemaVersion" ) );
    EXPECT_EQ( "2.0.0", dt.Get<std::string>( "config.$defs.schemaVersion.const", "" ) );

    // config carries its own $schema declaration so JEdison auto-detects
    // the Draft 2020-12 dialect.
    EXPECT_EQ( "https://json-schema.org/draft/2020-12/schema",
               dt.Get<std::string>( "config.$schema", "" ) );

    // qnnSdkVersion.buildId — string from QnnSdkBuildId.h identifying the
    // QNN SDK package this build was compiled against (e.g.
    // "v2.45.0.260326154327"). Always present; non-empty.
    EXPECT_TRUE( dt.Exists( "qnnSdkVersion.buildId" ) );
    EXPECT_FALSE( dt.Get<std::string>( "qnnSdkVersion.buildId", "" ).empty() );

    // qnnSdkVersion.backendCoreApiVersion / backendApiVersion / systemApiVersion
    // are runtime-discovered (populated when QnnImpl walks the providers
    // list and calls backendGetApiVersion during Initialize). NOT
    // expected pre-init.
    EXPECT_FALSE( dt.Exists( "qnnSdkVersion.backendCoreApiVersion" ) );
    EXPECT_FALSE( dt.Exists( "qnnSdkVersion.backendApiVersion" ) );
    EXPECT_FALSE( dt.Exists( "qnnSdkVersion.systemApiVersion" ) );

    // Reference configuration examples — staticConfig and dynamicConfig
    // each carry an `examples` array (per JSON Schema 2020-12) so a tool
    // like JEdison can offer "load example" buttons in the form. At least
    // one example each.
    std::vector<DataTree> staticExamples;
    ret = dt.Get( "config.$defs.staticConfig.examples", staticExamples );
    EXPECT_EQ( QC_STATUS_OK, ret );
    EXPECT_GT( staticExamples.size(), 0u );

    std::vector<DataTree> dynamicExamples;
    ret = dt.Get( "config.$defs.dynamicConfig.examples", dynamicExamples );
    EXPECT_EQ( QC_STATUS_OK, ret );
    EXPECT_GT( dynamicExamples.size(), 0u );

    // buffers — present but empty before model load.
    ASSERT_TRUE( dt.Exists( "buffers" ) );
    std::vector<DataTree> bufInputs, bufOutputs;
    ret = dt.Get( "buffers.inputs", bufInputs );
    EXPECT_EQ( QC_STATUS_OK, ret );
    EXPECT_EQ( 0u, bufInputs.size() );
    ret = dt.Get( "buffers.outputs", bufOutputs );
    EXPECT_EQ( QC_STATUS_OK, ret );
    EXPECT_EQ( 0u, bufOutputs.size() );

    // bufferIdMap — present but empty before model load. The node
    // populates it from input/output tensor names once the model is loaded;
    // the user can copy it verbatim into static.globalBufferIdMap as a
    // starting point for a custom mapping. (Output field is `bufferIdMap`;
    // the corresponding static config input field stays `globalBufferIdMap`
    // for cross-node API compatibility.)
    ASSERT_TRUE( dt.Exists( "bufferIdMap" ) );
    std::vector<DataTree> globalMap;
    ret = dt.Get( "bufferIdMap", globalMap );
    EXPECT_EQ( QC_STATUS_OK, ret );
    EXPECT_EQ( 0u, globalMap.size() );

    // model — should NOT be populated before init.
    EXPECT_FALSE( dt.Exists( "model.inputs" ) );
    EXPECT_FALSE( dt.Exists( "model.outputs" ) );

    // Dump the GetOptions output to a JSON file for offline inspection
    // (e.g. pasting `config` into JEdison). Written to the current working
    // directory; printed path on success.
    const char *kOutPath = "qnn_get_options.json";
    std::ofstream ofs( kOutPath );
    ASSERT_TRUE( ofs.is_open() ) << "failed to open " << kOutPath << " for write";
    ofs << opts;
    ofs.close();
    printf( "GetOptions output written to %s (%zu bytes)\n", kOutPath, opts.size() );

    // Post-init dump: run the same flow as the Perf test (binary load on
    // htp0) and re-emit GetOptions. After Init, the cached schema is
    // augmented with concrete model.inputs/outputs and bufferDescriptors
    // (bufferType="tensor" + tensorProps populated from the loaded model).
    Init( "PERF", "binary", "data/centernet/program.bin", "htp0" );
    std::string optsAfter;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( optsAfter ) );

    DataTree optionsAfterDt;
    ASSERT_EQ( QC_STATUS_OK, optionsAfterDt.Load( optsAfter, errors ) );
    std::vector<DataTree> modelInputs;
    std::vector<DataTree> modelOutputs;
    ASSERT_EQ( QC_STATUS_OK, optionsAfterDt.Get( "model.inputs", modelInputs ) );
    ASSERT_EQ( QC_STATUS_OK, optionsAfterDt.Get( "model.outputs", modelOutputs ) );

    const QCNodeConfigBase_t &runtimeConfig = cfgIfs.Get();
    EXPECT_EQ( QC_EXECUTE_MODE_SYNC, runtimeConfig.executeMode );
    EXPECT_EQ( QC_PROCESSOR_HTP0, runtimeConfig.processor );
    ASSERT_EQ( std::vector<uint32_t>( { 0U } ), runtimeConfig.coreIds );
    ASSERT_EQ( modelInputs.size(), runtimeConfig.inputs.size() );
    ASSERT_EQ( modelOutputs.size(), runtimeConfig.outputs.size() );
    ASSERT_FALSE( runtimeConfig.inputs.empty() );
    ASSERT_FALSE( runtimeConfig.outputs.empty() );
    EXPECT_FALSE( runtimeConfig.inputs[0].name.empty() );
    EXPECT_FALSE( runtimeConfig.outputs[0].name.empty() );
    EXPECT_EQ( QC_BUFFER_TYPE_TENSOR, runtimeConfig.inputs[0].bufferType );
    EXPECT_EQ( QC_BUFFER_TYPE_TENSOR, runtimeConfig.outputs[0].bufferType );
    const TensorProps_t *pInputProps =
            std::get_if<TensorProps_t>( &runtimeConfig.inputs[0].bufProps );
    const TensorProps_t *pOutputProps =
            std::get_if<TensorProps_t>( &runtimeConfig.outputs[0].bufProps );
    ASSERT_NE( nullptr, pInputProps );
    ASSERT_NE( nullptr, pOutputProps );

    std::vector<uint32_t> inputDims =
            modelInputs[0].Get<uint32_t>( "dims", std::vector<uint32_t>{} );
    std::vector<uint32_t> outputDims =
            modelOutputs[0].Get<uint32_t>( "dims", std::vector<uint32_t>{} );
    ASSERT_EQ( inputDims.size(), pInputProps->numDims );
    ASSERT_EQ( outputDims.size(), pOutputProps->numDims );
    EXPECT_TRUE( std::equal( inputDims.begin(), inputDims.end(), pInputProps->dims ) );
    EXPECT_TRUE( std::equal( outputDims.begin(), outputDims.end(), pOutputProps->dims ) );
    EXPECT_EQ( modelInputs[0].GetTensorType( "type", QC_TENSOR_TYPE_MAX ),
               pInputProps->tensorType );
    EXPECT_EQ( modelOutputs[0].GetTensorType( "type", QC_TENSOR_TYPE_MAX ),
               pOutputProps->tensorType );

    const std::string inputQuantizationType =
            modelInputs[0].Get<std::string>( "quantType", "none" );
    const std::string outputQuantizationType =
            modelOutputs[0].Get<std::string>( "quantType", "none" );
    const auto expectedInputEncoding = ( "scale_offset" == inputQuantizationType )
                                             ? QC_TENSOR_QUANTIZATION_SCALE_OFFSET
                                             : ( "axis_scale_offset" == inputQuantizationType )
                                                       ? QC_TENSOR_QUANTIZATION_AXIS_SCALE_OFFSET
                                                       : QC_TENSOR_QUANTIZATION_NONE;
    const auto expectedOutputEncoding = ( "scale_offset" == outputQuantizationType )
                                              ? QC_TENSOR_QUANTIZATION_SCALE_OFFSET
                                              : ( "axis_scale_offset" == outputQuantizationType )
                                                        ? QC_TENSOR_QUANTIZATION_AXIS_SCALE_OFFSET
                                                        : QC_TENSOR_QUANTIZATION_NONE;
    EXPECT_EQ( expectedInputEncoding, pInputProps->quantizationEncodingType );
    EXPECT_EQ( expectedOutputEncoding, pOutputProps->quantizationEncodingType );
    const auto inputScales = ( "scale_offset" == inputQuantizationType )
                                     ? std::vector<float>{ modelInputs[0].Get<float>( "quantScale", 1.0f ) }
                                     : modelInputs[0].Get<float>( "quantScales", std::vector<float>{} );
    const auto inputOffsets =
            ( "scale_offset" == inputQuantizationType )
                    ? std::vector<int32_t>{ modelInputs[0].Get<int32_t>( "quantOffset", 0 ) }
                    : modelInputs[0].Get<int32_t>( "quantOffsets", std::vector<int32_t>{} );
    const auto outputScales =
            ( "scale_offset" == outputQuantizationType )
                    ? std::vector<float>{ modelOutputs[0].Get<float>( "quantScale", 1.0f ) }
                    : modelOutputs[0].Get<float>( "quantScales", std::vector<float>{} );
    const auto outputOffsets =
            ( "scale_offset" == outputQuantizationType )
                    ? std::vector<int32_t>{ modelOutputs[0].Get<int32_t>( "quantOffset", 0 ) }
                    : modelOutputs[0].Get<int32_t>( "quantOffsets", std::vector<int32_t>{} );
    EXPECT_EQ( inputScales, pInputProps->quantScales );
    EXPECT_EQ( inputOffsets, pInputProps->quantOffsets );
    EXPECT_EQ( outputScales, pOutputProps->quantScales );
    EXPECT_EQ( outputOffsets, pOutputProps->quantOffsets );

    const char *kOutPathAfter = "qnn_get_options_after_init.json";
    std::ofstream ofs2( kOutPathAfter );
    ASSERT_TRUE( ofs2.is_open() ) << "failed to open " << kOutPathAfter << " for write";
    ofs2 << optsAfter;
    ofs2.close();
    printf( "GetOptions output (post-init) written to %s (%zu bytes)\n", kOutPathAfter,
            optsAfter.size() );

    Deinit();
    EXPECT_TRUE( runtimeConfig.inputs.empty() );
    EXPECT_TRUE( runtimeConfig.outputs.empty() );
}

TEST( QNN, AsyncExecuteRequiresCallback )
{
    Qnn qnn;
    DataTree dt;
    dt.Set<std::string>( "static.name", "ASYNC_NO_CALLBACK" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );
    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );
    dt.Set<std::string>( "static.executeMode", "async" );

    QCNodeInit_t config = { dt.Dump() };
    EXPECT_EQ( QC_STATUS_BAD_ARGUMENTS, qnn.Initialize( config ) );
}

// Reset() side effects: DeInit() must clear model.*, buffers.*, and
// bufferIdMap while leaving the schema intact.
TEST_F( QnnTest, GetOptions_PostDeInit_ClearsModel )
{
    Init( "PostDeInitClear", "binary", "data/centernet/program.bin", "htp0" );

    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();

    // Snapshot post-init: model + buffers + bufferIdMap must be populated
    // once GetInputTensors / GetOutputTensors succeed.
    std::string optsAfterInit;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( optsAfterInit ) );
    DataTree dtAfterInit;
    ASSERT_EQ( QC_STATUS_OK, dtAfterInit.Load( optsAfterInit, errors ) );

    std::vector<DataTree> inputsAfterInit;
    std::vector<DataTree> outputsAfterInit;
    ASSERT_EQ( QC_STATUS_OK, dtAfterInit.Get( "model.inputs", inputsAfterInit ) );
    ASSERT_EQ( QC_STATUS_OK, dtAfterInit.Get( "model.outputs", outputsAfterInit ) );
    EXPECT_GT( inputsAfterInit.size(), 0u );
    EXPECT_GT( outputsAfterInit.size(), 0u );

    std::vector<DataTree> bufInputsAfterInit;
    std::vector<DataTree> bufOutputsAfterInit;
    ASSERT_EQ( QC_STATUS_OK, dtAfterInit.Get( "buffers.inputs", bufInputsAfterInit ) );
    ASSERT_EQ( QC_STATUS_OK, dtAfterInit.Get( "buffers.outputs", bufOutputsAfterInit ) );
    EXPECT_GT( bufInputsAfterInit.size(), 0u );
    EXPECT_GT( bufOutputsAfterInit.size(), 0u );

    std::vector<DataTree> globalMapAfterInit;
    ASSERT_EQ( QC_STATUS_OK, dtAfterInit.Get( "bufferIdMap", globalMapAfterInit ) );
    EXPECT_GT( globalMapAfterInit.size(), 0u );

    // DeInitialize() invokes QnnConfig::Reset(), which clears the
    // model-derived keys and re-dumps m_options.
    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    // Post-DeInit GetOptions: GetInputTensors() returns BAD_STATE
    // because the model is unloaded; m_options still carries the
    // Reset()-cleared schema-only view (options assignment at the
    // tail of GetOptions runs regardless of the returned status).
    std::string optsAfterDeInit;
    EXPECT_EQ( QC_STATUS_BAD_STATE, cfgIfs.GetOptions( optsAfterDeInit ) );
    DataTree dtAfterDeInit;
    ASSERT_EQ( QC_STATUS_OK, dtAfterDeInit.Load( optsAfterDeInit, errors ) );

    // Schema (config.$defs.*) must still be present — Reset() only
    // touches model.* / buffers.* / bufferIdMap.
    EXPECT_TRUE( dtAfterDeInit.Exists( "config.$defs.staticConfig" ) );
    EXPECT_TRUE( dtAfterDeInit.Exists( "config.$defs.dynamicConfig" ) );
    EXPECT_TRUE( dtAfterDeInit.Exists( "config.$defs.schemaVersion" ) );

    // Model-derived arrays cleared to empty.
    std::vector<DataTree> inputsAfterDeInit;
    std::vector<DataTree> outputsAfterDeInit;
    ASSERT_EQ( QC_STATUS_OK, dtAfterDeInit.Get( "model.inputs", inputsAfterDeInit ) );
    ASSERT_EQ( QC_STATUS_OK, dtAfterDeInit.Get( "model.outputs", outputsAfterDeInit ) );
    EXPECT_EQ( 0u, inputsAfterDeInit.size() );
    EXPECT_EQ( 0u, outputsAfterDeInit.size() );

    std::vector<DataTree> bufInputsAfterDeInit;
    std::vector<DataTree> bufOutputsAfterDeInit;
    ASSERT_EQ( QC_STATUS_OK, dtAfterDeInit.Get( "buffers.inputs", bufInputsAfterDeInit ) );
    ASSERT_EQ( QC_STATUS_OK, dtAfterDeInit.Get( "buffers.outputs", bufOutputsAfterDeInit ) );
    EXPECT_EQ( 0u, bufInputsAfterDeInit.size() );
    EXPECT_EQ( 0u, bufOutputsAfterDeInit.size() );

    std::vector<DataTree> globalMapAfterDeInit;
    ASSERT_EQ( QC_STATUS_OK, dtAfterDeInit.Get( "bufferIdMap", globalMapAfterDeInit ) );
    EXPECT_EQ( 0u, globalMapAfterDeInit.size() );
}

// Reset() guard: Init + DeInit with no GetOptions() call in between
// must hit the `false == m_bSchemaLoaded` branch and skip the tree
// clears — no crash, no state corruption. The subsequent first-ever
// GetOptions() must still build the schema cleanly.
TEST_F( QnnTest, GetOptions_Reset_PreSchemaLoad )
{
    // qnn is default-constructed, m_bSchemaLoaded is false, m_optionsTree
    // is empty, GetOptions() has never been called.
    Init( "ResetPreSchemaLoad", "binary", "data/centernet/program.bin", "htp0" );
    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    // First-ever GetOptions() after DeInit: schema loads (m_bSchemaLoaded
    // false -> true), GetInputTensors returns BAD_STATE (model unloaded),
    // status stays BAD_STATE. m_options carries the schema-only view.
    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string opts;
    EXPECT_EQ( QC_STATUS_BAD_STATE, cfgIfs.GetOptions( opts ) );

    DataTree dt;
    ASSERT_EQ( QC_STATUS_OK, dt.Load( opts, errors ) );
    EXPECT_TRUE( dt.Exists( "config.$defs.staticConfig" ) );

    // model.* absent — schema-only view, never populated.
    EXPECT_FALSE( dt.Exists( "model.inputs" ) );
    EXPECT_FALSE( dt.Exists( "model.outputs" ) );

    // Idempotency: a second DeInitialize() must be safe (state is
    // already INITIAL -> BAD_STATE) and must not crash. Reset() now
    // runs with m_bSchemaLoaded=true (set by the GetOptions() above),
    // so it takes the tree-clear branch — legitimately adding empty
    // model.inputs/outputs to m_optionsTree that weren't there in
    // `opts`. We check semantics, not byte-for-byte equality.
    ret = qnn.DeInitialize();
    EXPECT_EQ( QC_STATUS_BAD_STATE, ret );

    std::string opts2;
    EXPECT_EQ( QC_STATUS_BAD_STATE, cfgIfs.GetOptions( opts2 ) );

    DataTree dt2;
    ASSERT_EQ( QC_STATUS_OK, dt2.Load( opts2, errors ) );
    EXPECT_TRUE( dt2.Exists( "config.$defs.staticConfig" ) );

    // Model arrays present (added by Reset() on the 2nd DeInit path)
    // but empty — no real tensor data since the model was never
    // re-loaded.
    std::vector<DataTree> inputs2;
    std::vector<DataTree> outputs2;
    ASSERT_EQ( QC_STATUS_OK, dt2.Get( "model.inputs", inputs2 ) );
    ASSERT_EQ( QC_STATUS_OK, dt2.Get( "model.outputs", outputs2 ) );
    EXPECT_EQ( 0u, inputs2.size() );
    EXPECT_EQ( 0u, outputs2.size() );
}

TEST_F( QnnTest, RegisterBuffer )
{
    Init( "MODEL_FROM_BUF", "binary", "data/centernet/program.bin", "htp0" );
    AllocateBuffers();
    Start();
    Execute();
    Stop();
    Deinit();

    uint32_t globalIdx = 0;
    std::vector<uint32_t> bufferIds;
    for ( auto &bufDesc : inputs )
    {
        config.buffers.push_back( bufDesc );
        bufferIds.push_back( globalIdx );
        globalIdx++;
    }
    for ( auto &bufDesc : outputs )
    {
        config.buffers.push_back( bufDesc );
        bufferIds.push_back( globalIdx );
        globalIdx++;
    }

    dt.Set<uint32_t>( "static.bufferIds", bufferIds );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );
    Start();
    Execute();
    Stop();
    Deinit();

    // give an invalid buffer id
    bufferIds.push_back( bufferIds.size() );
    dt.Set<uint32_t>( "static.bufferIds", bufferIds );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

    BufferDescriptor_t bufDummy;
    config.buffers.push_back( bufDummy );
    dt.Set<uint32_t>( "static.bufferIds", bufferIds );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_INVALID_BUF, ret );

    // give a invalid DMA memory
    config.buffers.pop_back();
    TensorDescriptor_t nonDmaDesc = inputs[0];
    nonDmaDesc.pBuf = (void *) UINT64_MAX;
    nonDmaDesc.dmaHandle = (uint64_t) UINT64_MAX;
    config.buffers.push_back( nonDmaDesc );
    dt.Set<uint32_t>( "static.bufferIds", bufferIds );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_FAIL, ret );

    // give an rpcmem
    config.buffers.pop_back();
    TensorDescriptor_t rpcmemDesc = inputs[0];
    rpcmemDesc.pBuf = rpcmem_alloc( RPCMEM_DEFAULT_HEAP, RPCMEM_DEFAULT_FLAGS, rpcmemDesc.size );
#if defined( __QNXNTO__ )
    pmem_handle_t pmemHandle;
    int result = pmem_get_phandle( rpcmemDesc.pBuf, PMEM_DSP_ID, &pmemHandle );
    ASSERT_EQ( 0, result );
    rpcmemDesc.dmaHandle = (uint64_t) pmemHandle;
#else
    int dmaHandle = rpcmem_to_dmabuf_fd( rpcmemDesc.pBuf );
    rpcmemDesc.dmaHandle = (uint64_t) dmaHandle;
#endif
    config.buffers.push_back( rpcmemDesc );
    dt.Set<uint32_t>( "static.bufferIds", bufferIds );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );
}

TEST( QNN, LoadModel )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn;
    DataTree dt;
    dt.Set<std::string>( "static.name", "LOAD_MODEL" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );
    dt.Set<std::string>( "static.processorType", "htp0" );

    QCNodeInit_t config;
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

    dt.Set<std::string>( "static.modelPath", "data/noexistingfile.bin" );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

    dt.Set<std::string>( "static.modelPath", "data/centernet/zero_buffer_size.bin" );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_FAIL, ret );

    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.loadType", "library" );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_FAIL, ret );
}

TEST_F( QnnTest, StateMachine )
{
    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string options;
    ASSERT_EQ( QC_STATUS_BAD_STATE, cfgIfs.GetOptions( options ) );
    // Pre-init: GetOptions() now returns the self-describing config schema
    // (m_bSchemaLoaded path) even before Initialize() is called. The schema
    // JSON is non-empty and contains the "config" key; model-derived keys
    // (model.inputs / model.outputs) are absent until Initialize() succeeds.
    ASSERT_FALSE( options.empty() );
    ASSERT_NE( std::string::npos, options.find( "\"config\"" ) );
    ASSERT_EQ( std::string::npos, options.find( "\"model\"" ) );

    ret = qnn.Start();
    ASSERT_EQ( QC_STATUS_BAD_STATE, ret );

    ret = qnn.Stop();
    ASSERT_EQ( QC_STATUS_BAD_STATE, ret );

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_BAD_STATE, ret );

    DataTree dtp;
    dtp.Set<bool>( "dynamic.enablePerf", true );
    ret = cfgIfs.VerifyAndSet( dtp.Dump(), errors );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

    Qnn_Perf_t perf = { 0, 0, 0, 0 };
    QCNodeMonitoringIfs &monitorIfs = qnn.GetMonitoringIfs();
    uint32_t size = sizeof( perf );
    ret = monitorIfs.Place( &perf, size );
    ASSERT_EQ( QC_STATUS_BAD_STATE, ret );

    QCObjectState_e state = qnn.GetState();
    ASSERT_EQ( QC_OBJECT_STATE_INITIAL, state );

    Init( "StateMachine", "binary", "data/centernet/program.bin", "htp0" );
    state = qnn.GetState();
    ASSERT_EQ( QC_OBJECT_STATE_READY, state );

    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_BAD_STATE, ret );

    AllocateBuffers();

    ret = qnn.ProcessFrameDescriptor( *pFrameDesc );
    ASSERT_EQ( QC_STATUS_BAD_STATE, ret );

    Start();
    state = qnn.GetState();
    ASSERT_EQ( QC_OBJECT_STATE_RUNNING, state );

    Stop();
    state = qnn.GetState();
    ASSERT_EQ( QC_OBJECT_STATE_READY, state );

    Deinit();
    state = qnn.GetState();
    ASSERT_EQ( QC_OBJECT_STATE_INITIAL, state );
}

TEST( QNN, LoadOpPackage )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn;
    BufferManager bufMgr( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "OP_PKG" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );

    dt.Set<std::string>( "static.modelPath", "data/bevdet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );
    std::vector<DataTree> udoPkgs;

    // empty udoPackages;
    dt.Set( "static.udoPackages", udoPkgs );
    QCNodeInit_t config = { dt.Dump() };
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_FAIL, ret );

    // invalid so
    DataTree udt;
    udt.Set<std::string>( "udoLibPath", "invalid.so" );
    udt.Set<std::string>( "interfaceProvider", "AutoAiswOpPackageInterfaceProvider" );
    udoPkgs.push_back( udt );
    dt.Set( "static.udoPackages", udoPkgs );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_FAIL, ret );

    udt.Set<std::string>( "udoLibPath", "libQnnAutoAiswOpPackage.so" );
    udt.Set<std::string>( "interfaceProvider", "AutoAiswOpPackageInterfaceProvider" );
    udoPkgs.clear();
    udoPkgs.push_back( udt );
    dt.Set( "static.udoPackages", udoPkgs );
    config.config = dt.Dump();
    printf( "config: %s\n", config.config.c_str() );
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Start();
    ASSERT_EQ( QC_STATUS_OK, ret );

    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string options;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );

    printf( "options: %s\n", options.c_str() );
    DataTree optionsDt;
    std::vector<DataTree> inputDts;
    std::vector<DataTree> outputDts;
    ret = optionsDt.Load( options, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = optionsDt.Get( "model.inputs", inputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = optionsDt.Get( "model.outputs", outputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );

    NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );
    uint32_t globalIdx = 0;
    std::vector<TensorDescriptor_t> inputs;
    inputs.reserve( inputDts.size() );
    for ( auto &inDt : inputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( inDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        inputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }
    std::vector<TensorDescriptor_t> outputs;
    outputs.reserve( outputDts.size() );
    for ( auto &outDt : outputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( outDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        outputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }

    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Stop();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        ret = bufMgr.Free( inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        ret = bufMgr.Free( outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
}

TEST( QNN, DataType )
{
    QCNodeID_t nodeId;
    Logger logger;
    logger.Init( "QNN_DATA_TYPE" );
    QnnImpl qnn( nodeId, logger );
    EXPECT_EQ( QNN_DATATYPE_INT_8, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_INT_8 ) );
    EXPECT_EQ( QNN_DATATYPE_INT_16, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_INT_16 ) );
    EXPECT_EQ( QNN_DATATYPE_INT_32, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_INT_32 ) );
    EXPECT_EQ( QNN_DATATYPE_INT_64, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_INT_64 ) );
    EXPECT_EQ( QNN_DATATYPE_UINT_8, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_UINT_8 ) );
    EXPECT_EQ( QNN_DATATYPE_UINT_16, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_UINT_16 ) );
    EXPECT_EQ( QNN_DATATYPE_UINT_32, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_UINT_32 ) );
    EXPECT_EQ( QNN_DATATYPE_UINT_64, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_UINT_64 ) );
    EXPECT_EQ( QNN_DATATYPE_FLOAT_16, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_FLOAT_16 ) );
    EXPECT_EQ( QNN_DATATYPE_FLOAT_32, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_FLOAT_32 ) );
    EXPECT_EQ( QNN_DATATYPE_FLOAT_64, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_FLOAT_64 ) );
    EXPECT_EQ( QNN_DATATYPE_SFIXED_POINT_8,
               qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_SFIXED_POINT_8 ) );
    EXPECT_EQ( QNN_DATATYPE_SFIXED_POINT_16,
               qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_SFIXED_POINT_16 ) );
    EXPECT_EQ( QNN_DATATYPE_SFIXED_POINT_32,
               qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_SFIXED_POINT_32 ) );
    EXPECT_EQ( QNN_DATATYPE_UFIXED_POINT_8,
               qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_UFIXED_POINT_8 ) );
    EXPECT_EQ( QNN_DATATYPE_UFIXED_POINT_16,
               qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_UFIXED_POINT_16 ) );
    EXPECT_EQ( QNN_DATATYPE_UFIXED_POINT_32,
               qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_UFIXED_POINT_32 ) );

    EXPECT_EQ( QNN_DATATYPE_BOOL_8, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_BOOL_8 ) );

    EXPECT_EQ( QNN_DATATYPE_UNDEFINED, qnn.SwitchToQnnDataType( QC_TENSOR_TYPE_MAX ) );

    EXPECT_EQ( QC_TENSOR_TYPE_INT_8, qnn.SwitchFromQnnDataType( QNN_DATATYPE_INT_8 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_INT_16, qnn.SwitchFromQnnDataType( QNN_DATATYPE_INT_16 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_INT_32, qnn.SwitchFromQnnDataType( QNN_DATATYPE_INT_32 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_INT_64, qnn.SwitchFromQnnDataType( QNN_DATATYPE_INT_64 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_UINT_8, qnn.SwitchFromQnnDataType( QNN_DATATYPE_UINT_8 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_UINT_16, qnn.SwitchFromQnnDataType( QNN_DATATYPE_UINT_16 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_UINT_32, qnn.SwitchFromQnnDataType( QNN_DATATYPE_UINT_32 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_UINT_64, qnn.SwitchFromQnnDataType( QNN_DATATYPE_UINT_64 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_FLOAT_16, qnn.SwitchFromQnnDataType( QNN_DATATYPE_FLOAT_16 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_FLOAT_32, qnn.SwitchFromQnnDataType( QNN_DATATYPE_FLOAT_32 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_FLOAT_64, qnn.SwitchFromQnnDataType( QNN_DATATYPE_FLOAT_64 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_SFIXED_POINT_8,
               qnn.SwitchFromQnnDataType( QNN_DATATYPE_SFIXED_POINT_8 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_SFIXED_POINT_16,
               qnn.SwitchFromQnnDataType( QNN_DATATYPE_SFIXED_POINT_16 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_SFIXED_POINT_32,
               qnn.SwitchFromQnnDataType( QNN_DATATYPE_SFIXED_POINT_32 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_UFIXED_POINT_8,
               qnn.SwitchFromQnnDataType( QNN_DATATYPE_UFIXED_POINT_8 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_UFIXED_POINT_16,
               qnn.SwitchFromQnnDataType( QNN_DATATYPE_UFIXED_POINT_16 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_UFIXED_POINT_32,
               qnn.SwitchFromQnnDataType( QNN_DATATYPE_UFIXED_POINT_32 ) );
    EXPECT_EQ( QC_TENSOR_TYPE_BOOL_8, qnn.SwitchFromQnnDataType( QNN_DATATYPE_BOOL_8 ) );

    EXPECT_EQ( QC_TENSOR_TYPE_MAX, qnn.SwitchFromQnnDataType( QNN_DATATYPE_UNDEFINED ) );

    QnnImplMonitorConfig_t &config = qnn.GetMonitorConfig();
}

TEST( QNN, CreateModelFromSo )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn;
    BufferManager bufMgr( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "FROM_SO" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "library" );
    dt.Set<std::string>( "static.processorType", "cpu" );

    // invalid path
    dt.Set<std::string>( "static.modelPath", "invalid.so" );
    QCNodeInit_t config = { dt.Dump() };
    ret = qnn.Initialize( config );
    EXPECT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

#if defined( __QNXNTO__ )
    std::string modelPath = "data/centernet/aarch64-qnx/libqride_centernet.so";
#else
    std::string modelPath = "data/centernet/aarch64-linux/libqride_centernet.so";
#endif
    dt.Set<std::string>( "static.modelPath", modelPath );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Start();
    ASSERT_EQ( QC_STATUS_OK, ret );

    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string options;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );

    DataTree optionsDt;
    std::vector<DataTree> inputDts;
    std::vector<DataTree> outputDts;
    ret = optionsDt.Load( options, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = optionsDt.Get( "model.inputs", inputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = optionsDt.Get( "model.outputs", outputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );

    NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );
    uint32_t globalIdx = 0;
    std::vector<TensorDescriptor_t> inputs;
    inputs.reserve( inputDts.size() );
    for ( auto &inDt : inputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( inDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        inputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }
    std::vector<TensorDescriptor_t> outputs;
    outputs.reserve( outputDts.size() );
    for ( auto &outDt : outputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( outDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        outputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }

    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Stop();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        ret = bufMgr.Free( inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        ret = bufMgr.Free( outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
}

TEST( QNN, DynamicBatchSize )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn;
    BufferManager bufMgr( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "DYN_BATCH" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );

    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );

    QCNodeInit_t config = { dt.Dump() };
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Start();
    ASSERT_EQ( QC_STATUS_OK, ret );


    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string options;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );
    DataTree optionsDt;
    std::vector<DataTree> inputDts;
    std::vector<DataTree> outputDts;
    ret = optionsDt.Load( options, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = optionsDt.Get( "model.inputs", inputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = optionsDt.Get( "model.outputs", outputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );

    uint32_t batchSize = 10;
    NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );
    uint32_t globalIdx = 0;
    std::vector<TensorDescriptor_t> inputs;
    inputs.reserve( inputDts.size() );
    for ( auto &inDt : inputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( inDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        props.dims[0] = batchSize;
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        inputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }

    std::vector<TensorDescriptor_t> outputs;
    outputs.reserve( outputDts.size() );
    for ( auto &outDt : outputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( outDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        props.dims[0] = batchSize;
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        outputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }

    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    batchSize = 3;
    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        inputs[i].dims[0] = batchSize;
        inputs[i].validSize = inputs[i].size / 10 * 3;
    }

    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        outputs[i].dims[0] = batchSize;
        outputs[i].validSize = outputs[i].size / 10 * 3;
    }

    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Stop();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        ret = bufMgr.Free( inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        ret = bufMgr.Free( outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
}

TEST( QNN, BufferFree )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn;
    BufferManager bufMgr( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "BUF_FREE" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );

    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );
    dt.Set<bool>( "static.deRegisterAllBuffersWhenStop", true );

    QCNodeInit_t config = { dt.Dump() };
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Start();
    ASSERT_EQ( QC_STATUS_OK, ret );

    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string options;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );

    DataTree optionsDt;
    std::vector<DataTree> inputDts;
    std::vector<DataTree> outputDts;
    ret = optionsDt.Load( options, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = optionsDt.Get( "model.inputs", inputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = optionsDt.Get( "model.outputs", outputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );

    NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );
    uint32_t globalIdx = 0;
    std::vector<TensorDescriptor_t> inputs;
    inputs.reserve( inputDts.size() );
    for ( auto &inDt : inputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( inDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        inputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }
    std::vector<TensorDescriptor_t> outputs;
    outputs.reserve( outputDts.size() );
    for ( auto &outDt : outputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( outDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        outputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }

    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Stop();
    ASSERT_EQ( QC_STATUS_OK, ret );

    globalIdx = 0;
    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        auto &inDt = inputDts[i];
        TensorProps_t props;
        ret = ConvertDtToProps( inDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        ret = bufMgr.Free( inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
        ret = bufMgr.Allocate( props, inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
        ret = frameDesc.SetBuffer( globalIdx, inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        auto &outDt = outputDts[i];
        TensorProps_t props;
        ret = ConvertDtToProps( outDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        ret = bufMgr.Free( outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
        ret = bufMgr.Allocate( props, outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
        ret = frameDesc.SetBuffer( globalIdx, outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }

    ret = qnn.Start();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Stop();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        ret = bufMgr.Free( inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        ret = bufMgr.Free( outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
}

TEST( QNN, OneBufferMutipleTensors )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn;
    BufferManager bufMgr( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "ONE_BUF_MUL_TS" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );

    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );

    QCNodeInit_t config = { dt.Dump() };
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Start();
    ASSERT_EQ( QC_STATUS_OK, ret );
    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string options;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );

    DataTree optionsDt;
    std::vector<DataTree> inputDts;
    std::vector<DataTree> outputDts;
    ret = optionsDt.Load( options, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = optionsDt.Get( "model.inputs", inputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = optionsDt.Get( "model.outputs", outputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );

    NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );
    NodeFrameDescriptor frameDesc1( inputDts.size() + outputDts.size() + 1 );
    uint32_t globalIdx = 0;
    uint32_t globalIdx1 = 0;
    std::vector<TensorDescriptor_t> inputs;
    inputs.reserve( inputDts.size() );
    for ( auto &inDt : inputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( inDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        inputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        ret = frameDesc1.SetBuffer( globalIdx1, inputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
        globalIdx1++;
    }
    std::vector<TensorDescriptor_t> outputs;
    uint32_t outputTotalSize = 0;
    outputs.reserve( outputDts.size() );
    for ( auto &outDt : outputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( outDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        outputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
        outputTotalSize += outputs.back().size;
    }
    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    /**************  one buffer  **************/
    std::vector<TensorDescriptor_t> outputs1;
    outputs1.resize( outputDts.size() );
    size_t offset = 0u;
    BufferDescriptor_t bufDesc;
    ret = bufMgr.Allocate( BufferProps_t( outputTotalSize ), bufDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        outputs1[i] = outputs[i];
        outputs1[i].pBuf = bufDesc.pBuf;
        outputs1[i].size = bufDesc.size;
        outputs1[i].dmaHandle = bufDesc.dmaHandle;
        outputs1[i].offset = offset;
        offset += outputs1[i].validSize;
        ret = frameDesc1.SetBuffer( globalIdx1, outputs1[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx1++;
    }

    ret = qnn.ProcessFrameDescriptor( frameDesc1 );
    ASSERT_EQ( QC_STATUS_OK, ret );

    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        std::string md5OneBuffer = MD5Sum( outputs1[i].GetDataPtr(), outputs1[i].GetDataSize() );
        std::string md5Output = MD5Sum( outputs[i].GetDataPtr(), outputs[i].GetDataSize() );
        EXPECT_EQ( md5OneBuffer, md5Output );
    }

    ret = qnn.Stop();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        ret = bufMgr.Free( inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        ret = bufMgr.Free( outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }

    ret = bufMgr.Free( bufDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );
}

TEST_F( QnnTest, TestAccuracy )
{
    Init( "SANITY", "binary", "data/centernet/program.bin", "htp0" );
    AllocateBuffers();
    Start();

    std::vector<std::string> inputDataPaths;
    inputDataPaths.push_back( "data/test/qnn/centernet/gd_uint8_input.raw" );
    ASSERT_EQ( inputDataPaths.size(), inputs.size() );
    for ( int i = 0; i < inputs.size(); ++i )
    {
        size_t inputSize = 0;
        void *pInputData = LoadRaw( inputDataPaths[i], inputSize );
        ASSERT_EQ( inputs[i].size, inputSize );
        memcpy( inputs[i].pBuf, pInputData, inputSize );
        free( pInputData );
    }
    Execute();

    std::vector<std::string> outputDataPaths;
    outputDataPaths.push_back( "data/test/qnn/centernet/gd_uint8_output_0.raw" );
    outputDataPaths.push_back( "data/test/qnn/centernet/gd_uint8_output_1.raw" );
    outputDataPaths.push_back( "data/test/qnn/centernet/gd_uint8_output_2.raw" );
    ASSERT_EQ( outputDataPaths.size(), outputs.size() );

    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        size_t outputSize = 0;
        void *pOutputData = LoadRaw( outputDataPaths[i], outputSize );
        ASSERT_EQ( outputs[i].size, outputSize );
        double cosSim = CosineSimilarity( (uint8_t *) pOutputData, (uint8_t *) outputs[i].pBuf,
                                          outputSize );
        printf( "output: %" PRIu64 ": cosine similarity = %f\n", i, (float) cosSim );
        ASSERT_GT( cosSim, 0.99d );
        free( pOutputData );
    }

    Stop();
    Deinit();
}

TEST( QNN, TwoModelWithSameBuffer )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn0, qnn1;
    BufferManager bufMgr( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "QNN0" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );

    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );

    QCNodeInit_t config = { dt.Dump() };
    ret = qnn0.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    dt.Set<std::string>( "static.name", "QNN1" );
    config.config = dt.Dump();
    ret = qnn1.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn0.Start();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn1.Start();
    ASSERT_EQ( QC_STATUS_OK, ret );

    QCNodeConfigIfs &cfgIfs = qnn0.GetConfigurationIfs();
    std::string options;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );

    DataTree optionsDt;
    std::vector<DataTree> inputDts;
    std::vector<DataTree> outputDts;
    ret = optionsDt.Load( options, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = optionsDt.Get( "model.inputs", inputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = optionsDt.Get( "model.outputs", outputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );

    NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );
    uint32_t globalIdx = 0;
    std::vector<TensorDescriptor_t> inputs;
    inputs.reserve( inputDts.size() );
    for ( auto &inDt : inputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( inDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        inputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }
    std::vector<TensorDescriptor_t> outputs;
    outputs.reserve( outputDts.size() );
    for ( auto &outDt : outputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( outDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        outputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }

    ret = qnn0.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn1.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn0.Stop();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn0.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn1.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn1.Stop();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn1.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );
    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        ret = bufMgr.Free( inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        ret = bufMgr.Free( outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
}

TEST( QNN, AsyncExecute )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::mutex mtx;
    std::string errors;
    Qnn qnn;
    BufferManager bufMgr( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "ASYNC" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );

    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );
    dt.Set<std::string>( "static.executeMode", "async" );

    QCNodeInit_t config = { dt.Dump(), Qnn_EventCallback };
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    EXPECT_EQ( QC_EXECUTE_MODE_ASYNC, cfgIfs.Get().executeMode );
    DataTree dtp;
    dtp.Set<bool>( "dynamic.enablePerf", true );
    ret = cfgIfs.VerifyAndSet( dtp.Dump(), errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Start();
    ASSERT_EQ( QC_STATUS_OK, ret );

    std::string options;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );

    DataTree optionsDt;
    std::vector<DataTree> inputDts;
    std::vector<DataTree> outputDts;
    ret = optionsDt.Load( options, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = optionsDt.Get( "model.inputs", inputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = optionsDt.Get( "model.outputs", outputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );

    NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );
    uint32_t globalIdx = 0;
    std::vector<TensorDescriptor_t> inputs;
    inputs.reserve( inputDts.size() );
    for ( auto &inDt : inputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( inDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        inputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }
    std::vector<TensorDescriptor_t> outputs;
    outputs.reserve( outputDts.size() );
    for ( auto &outDt : outputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( outDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        outputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }

    s_counter = 0;
    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );

    {
        std::unique_lock<std::mutex> lock( mtx );
        auto status = s_condVar.wait_for( lock, std::chrono::milliseconds( 1000 ) );
        ASSERT_EQ( std::cv_status::no_timeout, status );
        ASSERT_EQ( 1, s_counter );
        ASSERT_EQ( s_frameDesc, &frameDesc );
    }

    Qnn_Perf_t perf = { 0, 0, 0, 0 };
    QCNodeMonitoringIfs &monitorIfs = qnn.GetMonitoringIfs();
    uint32_t size = sizeof( perf );
    ret = monitorIfs.Place( &perf, size );
    ASSERT_EQ( QC_STATUS_OK, ret );

    printf( "perf(us): QNN=%" PRIu64 " RPC=%" PRIu64 " QNN ACC=%" PRIu64 " ACC=%" PRIu64 "\n",
            perf.entireExecTime, perf.rpcExecTimeCPU, perf.rpcExecTimeHTP, perf.rpcExecTimeAcc );

    auto begin = std::chrono::high_resolution_clock::now();
    for ( size_t i = 0; i < QNN_NOTIFY_PARAM_NUM; i++ )
    {
        ret = qnn.ProcessFrameDescriptor( frameDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    auto end = std::chrono::high_resolution_clock::now();

    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_FAIL, ret );

    double elpasedMs =
            (double) std::chrono::duration_cast<std::chrono::microseconds>( end - begin ).count() /
            1000.d;

    printf( "counter = %" PRIu64 ", async perf=%.3f ms\n", s_counter,
            (float) ( elpasedMs / QNN_NOTIFY_PARAM_NUM ) );

    std::this_thread::sleep_for(
            std::chrono::microseconds( perf.entireExecTime * QNN_NOTIFY_PARAM_NUM + 1000000 ) );
    {
        std::unique_lock<std::mutex> lock( mtx );
        s_condVar.wait_for( lock, std::chrono::milliseconds( 1 ) );
        ASSERT_EQ( 1 + QNN_NOTIFY_PARAM_NUM, s_counter );
    }

    ret = qnn.Stop();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        ret = bufMgr.Free( inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        ret = bufMgr.Free( outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
}

TEST( QNN, InputOutputCheck )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn;
    BufferManager bufMgr( { "IOCHK", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "ACCURACY" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );

    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );

    QCNodeInit_t config = { dt.Dump() };
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.Start();
    ASSERT_EQ( QC_STATUS_OK, ret );


    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string options;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );

    DataTree optionsDt;
    std::vector<DataTree> inputDts;
    std::vector<DataTree> outputDts;
    ret = optionsDt.Load( options, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = optionsDt.Get( "model.inputs", inputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = optionsDt.Get( "model.outputs", outputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );

    NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );
    uint32_t globalIdx = 0;
    std::vector<TensorDescriptor_t> inputs;
    inputs.reserve( inputDts.size() );
    for ( auto &inDt : inputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( inDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        inputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }
    std::vector<TensorDescriptor_t> outputs;
    outputs.reserve( outputDts.size() );
    for ( auto &outDt : outputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( outDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        outputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }

    NodeFrameDescriptor frameDesc2( inputDts.size() + outputDts.size() + 1 );
    QCBufferDescriptorBase_t dummy = frameDesc.GetBuffer( inputDts.size() + outputDts.size() + 1 );

    // force input 0 as invalid dummy buffer
    frameDesc2 = frameDesc;
    ret = frameDesc2.SetBuffer( 0, dummy );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = qnn.ProcessFrameDescriptor( frameDesc2 );
    ASSERT_EQ( QC_STATUS_INVALID_BUF, ret );

    frameDesc2 = frameDesc;
    ret = frameDesc2.SetBuffer( inputDts.size(), dummy );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = qnn.ProcessFrameDescriptor( frameDesc2 );
    ASSERT_EQ( QC_STATUS_INVALID_BUF, ret );

    // input tensor info
    TensorDescriptor_t tsDesc = inputs[0];
    tsDesc.pBuf = nullptr;
    frameDesc2 = frameDesc;
    ret = frameDesc2.SetBuffer( 0, tsDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = qnn.ProcessFrameDescriptor( frameDesc2 );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );
    tsDesc = inputs[0];

    tsDesc.tensorType = QC_TENSOR_TYPE_INT_8;
    ret = qnn.ProcessFrameDescriptor( frameDesc2 );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );
    tsDesc = inputs[0];

    tsDesc.numDims += 1;
    ret = qnn.ProcessFrameDescriptor( frameDesc2 );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );
    tsDesc = inputs[0];

    tsDesc.dims[1] += 1;
    ret = qnn.ProcessFrameDescriptor( frameDesc2 );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );
    tsDesc = inputs[0];

    // output tensor info
    tsDesc = outputs[0];
    tsDesc.pBuf = nullptr;
    frameDesc2 = frameDesc;
    ret = frameDesc2.SetBuffer( inputDts.size(), tsDesc );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = qnn.ProcessFrameDescriptor( frameDesc2 );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );
    tsDesc = outputs[0];

    tsDesc.tensorType = QC_TENSOR_TYPE_INT_8;
    ret = qnn.ProcessFrameDescriptor( frameDesc2 );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );
    tsDesc = outputs[0];

    tsDesc.numDims += 1;
    ret = qnn.ProcessFrameDescriptor( frameDesc2 );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );
    tsDesc = outputs[0];

    tsDesc.dims[1] += 1;
    ret = qnn.ProcessFrameDescriptor( frameDesc2 );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );
    tsDesc = outputs[0];

    ret = qnn.Stop();
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        ret = bufMgr.Free( inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        ret = bufMgr.Free( outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
}

TEST( QNN, ExecuteWithRegDeRegEachTime )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn;
    BufferManager bufMgr( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "SANITY" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );

    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );
    dt.Set<bool>( "static.deRegisterAllBuffersWhenStop", true );

    QCNodeInit_t config = { dt.Dump() };
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string options;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );

    DataTree optionsDt;
    std::vector<DataTree> inputDts;
    std::vector<DataTree> outputDts;
    ret = optionsDt.Load( options, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = optionsDt.Get( "model.inputs", inputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = optionsDt.Get( "model.outputs", outputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );

    NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );
    uint32_t globalIdx = 0;
    std::vector<TensorDescriptor_t> inputs;
    inputs.reserve( inputDts.size() );
    for ( auto &inDt : inputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( inDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        inputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }
    std::vector<TensorDescriptor_t> outputs;
    outputs.reserve( outputDts.size() );
    for ( auto &outDt : outputDts )
    {
        TensorProps_t props;
        ret = ConvertDtToProps( outDt, props );
        ASSERT_EQ( QC_STATUS_OK, ret );
        TensorDescriptor_t tensorDesc;
        ret = bufMgr.Allocate( props, tensorDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );
        outputs.push_back( tensorDesc );
        ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
        ASSERT_EQ( QC_STATUS_OK, ret );
        globalIdx++;
    }

    uint32_t loopNumber = 100;
    const char *envValue = getenv( "QNN_TEST_LOOP_NUMBER" );
    if ( nullptr != envValue )
    {
        loopNumber = (uint32_t) atoi( envValue );
    }
    for ( uint32_t l = 0; l < loopNumber; l++ )
    {
        printf( "ExecuteWithRegDeRegEachTime: %u\n", l );

        ret = qnn.Start();
        ASSERT_EQ( QC_STATUS_OK, ret );

        ret = qnn.ProcessFrameDescriptor( frameDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );

        ret = qnn.Stop();
        ASSERT_EQ( QC_STATUS_OK, ret );
    }

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    for ( size_t i = 0; i < inputs.size(); ++i )
    {
        ret = bufMgr.Free( inputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        ret = bufMgr.Free( outputs[i] );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
}

TEST( QNN, ExecuteWithAllocBufferEachTime )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn;
    BufferManager bufMgr( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "SANITY" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );

    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );
    dt.Set<bool>( "static.deRegisterAllBuffersWhenStop", true );
    QCNodeInit_t config = { dt.Dump() };
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_OK, ret );

    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    std::string options;
    ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );

    DataTree optionsDt;
    std::vector<DataTree> inputDts;
    std::vector<DataTree> outputDts;
    ret = optionsDt.Load( options, errors );
    ASSERT_EQ( QC_STATUS_OK, ret );

    ret = optionsDt.Get( "model.inputs", inputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );
    ret = optionsDt.Get( "model.outputs", outputDts );
    ASSERT_EQ( QC_STATUS_OK, ret );

    NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );

    uint32_t loopNumber = 100;
    const char *envValue = getenv( "QNN_TEST_LOOP_NUMBER" );
    if ( nullptr != envValue )
    {
        loopNumber = (uint32_t) atoi( envValue );
    }
    for ( uint32_t l = 0; l < loopNumber; l++ )
    {
        printf( "ExecuteWithAllocBufferEachTime: %u\n", l );
        uint32_t globalIdx = 0;
        std::vector<TensorDescriptor_t> inputs;
        inputs.reserve( inputDts.size() );
        for ( auto &inDt : inputDts )
        {
            TensorProps_t props;
            ret = ConvertDtToProps( inDt, props );
            ASSERT_EQ( QC_STATUS_OK, ret );
            TensorDescriptor_t tensorDesc;
            ret = bufMgr.Allocate( props, tensorDesc );
            ASSERT_EQ( QC_STATUS_OK, ret );
            inputs.push_back( tensorDesc );
            ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
            ASSERT_EQ( QC_STATUS_OK, ret );
            globalIdx++;
        }
        std::vector<TensorDescriptor_t> outputs;
        outputs.reserve( outputDts.size() );
        for ( auto &outDt : outputDts )
        {
            TensorProps_t props;
            ret = ConvertDtToProps( outDt, props );
            ASSERT_EQ( QC_STATUS_OK, ret );
            TensorDescriptor_t tensorDesc;
            ret = bufMgr.Allocate( props, tensorDesc );
            ASSERT_EQ( QC_STATUS_OK, ret );
            outputs.push_back( tensorDesc );
            ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
            ASSERT_EQ( QC_STATUS_OK, ret );
            globalIdx++;
        }

        ret = qnn.Start();
        ASSERT_EQ( QC_STATUS_OK, ret );
        ret = qnn.ProcessFrameDescriptor( frameDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );

        ret = qnn.Stop();
        ASSERT_EQ( QC_STATUS_OK, ret );

        for ( size_t i = 0; i < inputs.size(); ++i )
        {
            ret = bufMgr.Free( inputs[i] );
            ASSERT_EQ( QC_STATUS_OK, ret );
        }
        for ( size_t i = 0; i < outputs.size(); ++i )
        {
            ret = bufMgr.Free( outputs[i] );
            ASSERT_EQ( QC_STATUS_OK, ret );
        }
    }

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );
}

TEST( QNN, InitDeInitializeStress )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;
    Qnn qnn;
    BufferManager bufMgr( { "TENSOR", QC_NODE_TYPE_QNN, 0 } );
    DataTree dt;
    dt.Set<std::string>( "static.name", "SANITY" );
    dt.Set<uint32_t>( "static.id", 0 );
    dt.Set<std::string>( "static.loadType", "binary" );

    dt.Set<std::string>( "static.modelPath", "data/centernet/program.bin" );
    dt.Set<std::string>( "static.processorType", "htp0" );

    uint32_t loopNumber = 100;
    const char *envValue = getenv( "QNN_TEST_LOOP_NUMBER" );
    if ( nullptr != envValue )
    {
        loopNumber = (uint32_t) atoi( envValue );
    }
    for ( uint32_t l = 0; l < loopNumber; l++ )
    {
        printf( "InitDeInitializeStress: %u\n", l );

        QCNodeInit_t config = { dt.Dump() };
        ret = qnn.Initialize( config );
        ASSERT_EQ( QC_STATUS_OK, ret );

        ret = qnn.Start();
        ASSERT_EQ( QC_STATUS_OK, ret );

        QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
        std::string options;
        ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );

        DataTree optionsDt;
        std::vector<DataTree> inputDts;
        std::vector<DataTree> outputDts;
        ret = optionsDt.Load( options, errors );
        ASSERT_EQ( QC_STATUS_OK, ret );

        ret = optionsDt.Get( "model.inputs", inputDts );
        ASSERT_EQ( QC_STATUS_OK, ret );
        ret = optionsDt.Get( "model.outputs", outputDts );
        ASSERT_EQ( QC_STATUS_OK, ret );

        NodeFrameDescriptor frameDesc( inputDts.size() + outputDts.size() + 1 );
        uint32_t globalIdx = 0;
        std::vector<TensorDescriptor_t> inputs;
        inputs.reserve( inputDts.size() );
        for ( auto &inDt : inputDts )
        {
            TensorProps_t props;
            ret = ConvertDtToProps( inDt, props );
            ASSERT_EQ( QC_STATUS_OK, ret );
            TensorDescriptor_t tensorDesc;
            ret = bufMgr.Allocate( props, tensorDesc );
            ASSERT_EQ( QC_STATUS_OK, ret );
            inputs.push_back( tensorDesc );
            ret = frameDesc.SetBuffer( globalIdx, inputs.back() );
            ASSERT_EQ( QC_STATUS_OK, ret );
            globalIdx++;
        }
        std::vector<TensorDescriptor_t> outputs;
        outputs.reserve( outputDts.size() );
        for ( auto &outDt : outputDts )
        {
            TensorProps_t props;
            ret = ConvertDtToProps( outDt, props );
            ASSERT_EQ( QC_STATUS_OK, ret );
            TensorDescriptor_t tensorDesc;
            ret = bufMgr.Allocate( props, tensorDesc );
            ASSERT_EQ( QC_STATUS_OK, ret );
            outputs.push_back( tensorDesc );
            ret = frameDesc.SetBuffer( globalIdx, outputs.back() );
            ASSERT_EQ( QC_STATUS_OK, ret );
            globalIdx++;
        }

        ret = qnn.ProcessFrameDescriptor( frameDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );

        ret = qnn.Stop();
        ASSERT_EQ( QC_STATUS_OK, ret );

        ret = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_OK, ret );

        for ( size_t i = 0; i < inputs.size(); ++i )
        {
            ret = bufMgr.Free( inputs[i] );
            ASSERT_EQ( QC_STATUS_OK, ret );
        }
        for ( size_t i = 0; i < outputs.size(); ++i )
        {
            ret = bufMgr.Free( outputs[i] );
            ASSERT_EQ( QC_STATUS_OK, ret );
        }
    }
}

TEST_F( QnnTest, CovLogLevel )
{
    SetLogLevel( "VERBOSE" );
    Init( "LOGLEVEL", "binary", "data/centernet/program.bin", "htp0" );
    AllocateBuffers();
    Start();
    Execute();
    Stop();
    Deinit();

    SetLogLevel( "DEBUG" );
    Init( "LOGLEVEL", "binary", "data/centernet/program.bin", "htp0" );
    Start();
    Execute();
    Stop();
    Deinit();

    SetLogLevel( "INFO" );
    Init( "LOGLEVEL", "binary", "data/centernet/program.bin", "htp0" );
    Start();
    Execute();
    Stop();
    Deinit();

    SetLogLevel( "WARN" );
    Init( "LOGLEVEL", "binary", "data/centernet/program.bin", "htp0" );
    Start();
    Execute();
    Stop();
    Deinit();
}

TEST_F( QnnTest, QnnConfig )
{
    QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
    SetupConfig( "", "binary", "data/centernet/program.bin", "htp0" );
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "no name specified, " );

    SetupConfig( "QCFG", "binary", "data/centernet/program.bin", "htp0", "QNNx" );
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the type is not QNN, " );

    SetupConfig( "QCFG", "binary", "data/centernet/program.bin", "htp0", "QNNx", UINT32_MAX );
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the type is not QNN, the id is empty, " );

    SetupConfig( "QCFG", "binary", "data/centernet/program.bin", "htpx" );
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the processorType htpx is invalid, " );

    SetupConfig( "QCFG", "binary", "data/centernet/program.bin", "htp0" );
    dt.Set<std::string>( "static.executeMode", "invalid" );
    config.config = dt.Dump();
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the executeMode invalid is invalid, " );

    std::vector<std::string> validProcessors = { "htp0", "htp1", "htp2", "htp3", "cpu", "gpu" };
    for ( auto &processor : validProcessors )
    {
        SetupConfig( "QCFG", "binary", "data/centernet/program.bin", processor );
        ret = cfgIfs.VerifyAndSet( config.config, errors );
        ASSERT_EQ( ret, QC_STATUS_OK );
    }

    SetupConfig( "QCFG", "binary", "data/centernet/program.bin", "htp0", "QNN", 1, "invalid perf" );
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the perfProfile invalid perf is invalid, " );

    std::vector<std::string> validPerfs = { "default",
                                            "low_balanced",
                                            "balanced",
                                            "high_performance",
                                            "sustained_high_performance",
                                            "burst",
                                            "low_power_saver",
                                            "power_saver",
                                            "high_power_saver",
                                            "extreme_power_saver" };
    for ( auto &perfProfile : validPerfs )
    {
        SetupConfig( "QCFG", "binary", "data/centernet/program.bin", "htp0", "QNN", 1,
                     perfProfile );
        ret = cfgIfs.VerifyAndSet( config.config, errors );
        ASSERT_EQ( ret, QC_STATUS_OK );

        Initialize( "QCFG", "binary", "data/centernet/program.bin", "htp0", "QNN", 1, perfProfile );
        if ( ret != QC_STATUS_OK )
        {
            printf( "setting perf %s failed\n", perfProfile.c_str() );
        }
        else
        {
            printf( "setting perf %s OK\n", perfProfile.c_str() );
            Deinit();
        }
    }

    SetupConfig( "QCFG", "binary", "invalid.bin", "htp0" );
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the modelPath <invalid.bin> is invalid, " );

    SetupConfig( "QCFG", "invalid", "data/centernet/program.bin", "htp0" );
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the loadType <invalid> is invalid, " );

    SetupConfig( "QCFG", "buffer", "data/centernet/program.bin", "htp0" );
    dt.Set<uint32_t>( "static.contextBufferId", UINT32_MAX );   // override with invalid ID
    config.config = dt.Dump();
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the contextBufferId is empty, " );

    SetupConfig( "QCFG", "buffer", "data/centernet/program.bin", "htp0" );
    std::vector<uint32_t> bufferIds;
    dt.Set<uint32_t>( "static.bufferIds", bufferIds );
    config.config = dt.Dump();
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the bufferIds is invalid, " );


    SetupConfig( "QCFG", "binary", "data/centernet/program.bin", "htp0", "QNN", 0, "default",
                 "invprio" );
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the priority is invalid, " );

    std::vector<std::string> validPrios = { "low", "normal", "normal_high", "high" };
    for ( auto &prio : validPrios )
    {
        SetupConfig( "QCFG", "binary", "data/centernet/program.bin", "htp0", "QNN", 0, "default",
                     prio );
        ret = cfgIfs.VerifyAndSet( config.config, errors );
        ASSERT_EQ( ret, QC_STATUS_OK );
    }

    SetupConfig( "QCFG", "buffer", "data/centernet/program.bin", "htp0" );
    dt.Set<std::string>( "static.udoPackages", "invalid" );
    config.config = dt.Dump();
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the udoPackages is invalid, " );

    SetupConfig( "QCFG", "buffer", "data/centernet/program.bin", "htp0" );
    std::vector<DataTree> udoPkgs;
    DataTree udt;
    udt.Set<std::string>( "udoLibPath", "" );
    udt.Set<std::string>( "interfaceProvider", "" );
    udoPkgs.push_back( udt );
    dt.Set( "static.udoPackages", udoPkgs );
    config.config = dt.Dump();
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the udo 0 library path is empty, the udo 0 interface is empty, " );

    SetupConfig( "QCFG", "buffer", "data/centernet/program.bin", "htp0" );
    dt.Set<std::string>( "static.globalBufferIdMap", "invalid" );
    config.config = dt.Dump();
    ret = cfgIfs.VerifyAndSet( config.config, errors );
    ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    ASSERT_EQ( errors, "the globalBufferIdMap is invalid, " );

    {
        SetupConfig( "QCFG", "buffer", "data/centernet/program.bin", "htp0" );
        std::vector<DataTree> globalBufferMaps;
        DataTree gbm;
        gbm.Set<std::string>( "name", "" );
        gbm.Set<uint32_t>( "id", UINT32_MAX );
        globalBufferMaps.push_back( gbm );
        dt.Set( "static.globalBufferIdMap", globalBufferMaps );
        config.config = dt.Dump();
        ret = cfgIfs.VerifyAndSet( config.config, errors );
        ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
        ASSERT_EQ( errors, "the globalIdMap 0 name is empty, the globalIdMap 0 id is empty, " );
    }

    {
        SetupConfig( "QCFG", "buffer", "data/centernet/program.bin", "htp0" );
        std::vector<DataTree> globalBufferMaps;
        DataTree gbm;
        gbm.Set<std::string>( "name", "input0" );
        gbm.Set<uint32_t>( "id", 0 );
        globalBufferMaps.push_back( gbm );
        gbm.Set<std::string>( "name", "output0" );
        gbm.Set<uint32_t>( "id", 1 );
        globalBufferMaps.push_back( gbm );
        dt.Set( "static.globalBufferIdMap", globalBufferMaps );
        config.config = dt.Dump();
        ret = cfgIfs.VerifyAndSet( config.config, errors );
        ASSERT_EQ( ret, QC_STATUS_OK );

        DataTree dtp;
        dtp.Set<bool>( "dynamic.invalid", true );
        ret = cfgIfs.VerifyAndSet( dtp.Dump(), errors );
        ASSERT_EQ( QC_STATUS_UNSUPPORTED, ret );
    }

    {
        Init( "SANITY", "binary", "data/centernet/program.bin", "htp0" );
        std::string options;
        ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options ) );
        std::string options2;
        ASSERT_EQ( QC_STATUS_OK, cfgIfs.GetOptions( options2 ) );
        ASSERT_EQ( options, options2 );
        Deinit();
    }
}

TEST_F( QnnTest, QnnMonitor )
{
    QCNodeMonitoringIfs &monitorIfs = qnn.GetMonitoringIfs();

    ret = monitorIfs.VerifyAndSet( "{}", errors );
    ASSERT_EQ( QC_STATUS_UNSUPPORTED, ret );

    {
        std::string options;
        ASSERT_EQ( QC_STATUS_UNSUPPORTED, monitorIfs.GetOptions( options ) );
    }

    {
        uint32_t maxSize = monitorIfs.GetMaximalSize();
        ASSERT_EQ( maxSize, sizeof( Qnn_Perf_t ) );
    }

    {
        uint32_t curSize = monitorIfs.GetCurrentSize();
        ASSERT_EQ( curSize, sizeof( Qnn_Perf_t ) );
    }

    {
        uint32_t size = sizeof( Qnn_Perf_t );
        ret = monitorIfs.Place( nullptr, size );
        ASSERT_EQ( ret, QC_STATUS_BAD_ARGUMENTS );
    }

    {
        const QCNodeMonitoringBase_t &cfgBase = monitorIfs.Get();
    }
}

TEST_F( QnnTest, GlobalBufferIdMap )
{
    globalBufferNames = std::vector<std::string>( { "input", "_256", "_259", "_262", "ERROR" } );
    globalBufferIds = std::vector<uint32_t>( { 13, 21, 11, 9, 17 } );
    Init( "QNN", "buffer", "data/centernet/program.bin", "htp0" );
    AllocateBuffers();
    Start();

    std::vector<std::string> inputDataPaths;
    inputDataPaths.push_back( "data/test/qnn/centernet/gd_uint8_input.raw" );
    ASSERT_EQ( inputDataPaths.size(), inputs.size() );
    for ( int i = 0; i < inputs.size(); ++i )
    {
        size_t inputSize = 0;
        void *pInputData = LoadRaw( inputDataPaths[i], inputSize );
        ASSERT_EQ( inputs[i].size, inputSize );
        memcpy( inputs[i].pBuf, pInputData, inputSize );
        free( pInputData );
    }
    Execute();

    std::vector<std::string> outputDataPaths;
    outputDataPaths.push_back( "data/test/qnn/centernet/gd_uint8_output_0.raw" );
    outputDataPaths.push_back( "data/test/qnn/centernet/gd_uint8_output_1.raw" );
    outputDataPaths.push_back( "data/test/qnn/centernet/gd_uint8_output_2.raw" );
    ASSERT_EQ( outputDataPaths.size(), outputs.size() );

    for ( size_t i = 0; i < outputs.size(); ++i )
    {
        size_t outputSize = 0;
        void *pOutputData = LoadRaw( outputDataPaths[i], outputSize );
        ASSERT_EQ( outputs[i].size, outputSize );
        double cosSim = CosineSimilarity( (uint8_t *) pOutputData, (uint8_t *) outputs[i].pBuf,
                                          outputSize );
        printf( "output: %" PRIu64 ": cosine similarity = %f\n", i, (float) cosSim );
        ASSERT_GT( cosSim, 0.99d );
        free( pOutputData );
    }

    Stop();
    Deinit();

    // missing one
    globalBufferNames = std::vector<std::string>( { "input", "_259", "_262", "ERROR" } );
    globalBufferIds = std::vector<uint32_t>( { 13, 11, 9, 17 } );
    Initialize( "QNN", "buffer", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

    // input with wrong name
    globalBufferNames = std::vector<std::string>( { "inputxxx", "_256", "_259", "_262", "ERROR" } );
    globalBufferIds = std::vector<uint32_t>( { 13, 21, 11, 9, 17 } );
    Initialize( "QNN", "buffer", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );

    // output with wrong name
    globalBufferNames = std::vector<std::string>( { "input", "_256", "_259xx", "_262", "ERROR" } );
    globalBufferIds = std::vector<uint32_t>( { 13, 21, 11, 9, 17 } );
    Initialize( "QNN", "buffer", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, ret );
}

void QnnLog_CallbackTest( QnnLog_Level_t logLevel, uint64_t timestamp, const char *fmt, ... )
{
    va_list args;
    va_start( args, fmt );
    QnnImplTest::QnnLog_Callback( fmt, logLevel, timestamp, args );
    va_end( args );
}

TEST( QNN, LogCallback )
{
    QnnLog_CallbackTest( QNN_LOG_LEVEL_ERROR, 0, "error message: %d", 1234 );
    QnnLog_CallbackTest( QNN_LOG_LEVEL_WARN, 1, "warn message: %d", 2234 );
    QnnLog_CallbackTest( QNN_LOG_LEVEL_INFO, 2, "info message: %d", 3234 );
    QnnLog_CallbackTest( QNN_LOG_LEVEL_VERBOSE, 3, "verbose message: %d", 4234 );
    QnnLog_CallbackTest( QNN_LOG_LEVEL_DEBUG, 4, "debug message: %d", 5234 );
    QnnLog_CallbackTest( QNN_LOG_LEVEL_MAX, 5, "max message: %d", 6234 );
}

TEST( QNN, memscpy )
{
    size_t copied;
    uint8_t dst[32];
    uint8_t src[64];

    for ( size_t i = 0; i < sizeof( src ); i++ )
    {
        src[i] = i;
    }

    copied = QnnImplTest::memscpy( dst, 32, src, 64 );
    ASSERT_EQ( copied, 32 );
    ASSERT_EQ( 0, memcmp( src, dst, 32 ) );

    copied = QnnImplTest::memscpy( nullptr, 32, src, 64 );
    ASSERT_EQ( copied, 0 );

    copied = QnnImplTest::memscpy( dst, 0, src, 64 );
    ASSERT_EQ( copied, 0 );

    copied = QnnImplTest::memscpy( dst, 32, nullptr, 64 );
    ASSERT_EQ( copied, 0 );

    copied = QnnImplTest::memscpy( dst, 32, src, 0 );
    ASSERT_EQ( copied, 0 );
}

TEST( QNN, QnnImplUnitTest )
{
    QCStatus_e status;
    QCNodeID_t nodeId;
    Logger logger;
    logger.Init( "UNIT_TEST" );
    {
        QnnImplTest qnn( nodeId, logger );
        status = qnn.GetQnnFunctionPointers( "libQnnNotExist.so", "libQnnModel.so", false );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        status = qnn.GetQnnFunctionPointers( "libQnnHtpNetRunExtensions.so", "libQnnModel.so",
                                             false );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        status = qnn.GetQnnFunctionPointers( "libQnnHtp.so", "libQnnModelNotExist.so", true );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        status = qnn.GetQnnFunctionPointers( "libQnnHtp.so", "libQnnHtpNetRunExtensions.so", true );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        status = qnn.GetQnnSystemFunctionPointers( "libQnnNotExist.so" );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        status = qnn.GetQnnSystemFunctionPointers( "libQnnHtpNetRunExtensions.so" );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        Qnn_Tensor_t src;
        QnnImplTest qnn( nodeId, logger );
        status = qnn.DeepCopyQnnTensorInfo( nullptr, &src );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        Qnn_Tensor_t dst;
        QnnImplTest qnn( nodeId, logger );
        status = qnn.DeepCopyQnnTensorInfo( &dst, nullptr );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        uint32_t dims[4] = { 1, 2, 3, 4 };
        Qnn_Tensor_t src = QNN_TENSOR_INIT, dst = QNN_TENSOR_INIT;
        src.version = QNN_TENSOR_VERSION_1;
        QNN_TENSOR_SET_NAME( &src, nullptr );
        QNN_TENSOR_SET_DIMENSIONS( &src, dims );
        QNN_TENSOR_SET_RANK( &src, 4 );
        Qnn_QuantizeParams_t quantizeParams = QNN_QUANTIZE_PARAMS_INIT;
        Qnn_ScaleOffset_t scaleOffsets[3] = { { 0.1, 100 }, { 0.2, 200 }, { 0.3, 300 } };
        quantizeParams.quantizationEncoding = QNN_QUANTIZATION_ENCODING_AXIS_SCALE_OFFSET;
        quantizeParams.axisScaleOffsetEncoding.axis = 2;
        quantizeParams.axisScaleOffsetEncoding.numScaleOffsets = 3;
        quantizeParams.axisScaleOffsetEncoding.scaleOffset = scaleOffsets;
        QNN_TENSOR_SET_QUANT_PARAMS( &src, quantizeParams );
        QnnImplTest qnn( nodeId, logger );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_OK, status );
        ASSERT_EQ( nullptr, QNN_TENSOR_GET_NAME( &dst ) );
        ASSERT_EQ( 4, QNN_TENSOR_GET_RANK( &dst ) );
        ASSERT_EQ( QNN_TENSOR_GET_DIMENSIONS( &src )[0], QNN_TENSOR_GET_DIMENSIONS( &dst )[0] );
        ASSERT_EQ( QNN_TENSOR_GET_DIMENSIONS( &src )[1], QNN_TENSOR_GET_DIMENSIONS( &dst )[1] );
        ASSERT_EQ( QNN_TENSOR_GET_DIMENSIONS( &src )[2], QNN_TENSOR_GET_DIMENSIONS( &dst )[2] );
        ASSERT_EQ( QNN_TENSOR_GET_DIMENSIONS( &src )[3], QNN_TENSOR_GET_DIMENSIONS( &dst )[3] );

        Qnn_QuantizeParams_t qParams = QNN_TENSOR_GET_QUANT_PARAMS( &dst );
        ASSERT_EQ( quantizeParams.quantizationEncoding, qParams.quantizationEncoding );
        ASSERT_EQ( quantizeParams.axisScaleOffsetEncoding.axis,
                   qParams.axisScaleOffsetEncoding.axis );
        ASSERT_EQ( quantizeParams.axisScaleOffsetEncoding.numScaleOffsets,
                   qParams.axisScaleOffsetEncoding.numScaleOffsets );
        ASSERT_EQ( quantizeParams.axisScaleOffsetEncoding.scaleOffset[0].scale,
                   qParams.axisScaleOffsetEncoding.scaleOffset[0].scale );
        ASSERT_EQ( quantizeParams.axisScaleOffsetEncoding.scaleOffset[1].scale,
                   qParams.axisScaleOffsetEncoding.scaleOffset[1].scale );
        ASSERT_EQ( quantizeParams.axisScaleOffsetEncoding.scaleOffset[2].scale,
                   qParams.axisScaleOffsetEncoding.scaleOffset[2].scale );
        ASSERT_EQ( quantizeParams.axisScaleOffsetEncoding.scaleOffset[0].offset,
                   qParams.axisScaleOffsetEncoding.scaleOffset[0].offset );
        ASSERT_EQ( quantizeParams.axisScaleOffsetEncoding.scaleOffset[1].offset,
                   qParams.axisScaleOffsetEncoding.scaleOffset[1].offset );
        ASSERT_EQ( quantizeParams.axisScaleOffsetEncoding.scaleOffset[2].offset,
                   qParams.axisScaleOffsetEncoding.scaleOffset[2].offset );

        qnn.FreeQnnTensor( dst );

        MockC_MallocCtrl( 1 );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_NOMEM, status );

        quantizeParams.axisScaleOffsetEncoding.numScaleOffsets = 0;
        QNN_TENSOR_SET_QUANT_PARAMS( &src, quantizeParams );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        quantizeParams.axisScaleOffsetEncoding.numScaleOffsets = 3;
        quantizeParams.axisScaleOffsetEncoding.scaleOffset = nullptr;
        QNN_TENSOR_SET_QUANT_PARAMS( &src, quantizeParams );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        quantizeParams.quantizationEncoding = QNN_QUANTIZATION_ENCODING_BLOCK;
        QNN_TENSOR_SET_QUANT_PARAMS( &src, quantizeParams );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_UNSUPPORTED, status );

        quantizeParams.quantizationEncoding = QNN_QUANTIZATION_ENCODING_UNDEFINED;
        QNN_TENSOR_SET_QUANT_PARAMS( &src, quantizeParams );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_OK, status );

        qnn.FreeQnnTensor( dst );

        QNN_TENSOR_SET_RANK( &src, 0 );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        quantizeParams.quantizationEncoding = QNN_QUANTIZATION_ENCODING_AXIS_SCALE_OFFSET;
        quantizeParams.axisScaleOffsetEncoding.scaleOffset = nullptr;
        QNN_TENSOR_SET_QUANT_PARAMS( &dst, quantizeParams );
        qnn.FreeQnnTensor( dst );

        QNN_TENSOR_SET_RANK( &src, 4 );
        QNN_TENSOR_SET_DIMENSIONS( &src, nullptr );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        uint32_t dims[4] = { 1, 2, 3, 4 };
        uint8_t isDynamic[4] = { 0, 1, 0, 0 };
        Qnn_Tensor_t src = QNN_TENSOR_INIT, dst = QNN_TENSOR_INIT;
        src.version = QNN_TENSOR_VERSION_2;
        QNN_TENSOR_SET_NAME( &src, nullptr );
        QNN_TENSOR_SET_DIMENSIONS( &src, dims );
        QNN_TENSOR_SET_RANK( &src, 4 );
        Qnn_QuantizeParams_t quantizeParams = QNN_QUANTIZE_PARAMS_INIT;
        quantizeParams.quantizationEncoding = QNN_QUANTIZATION_ENCODING_UNDEFINED;
        QNN_TENSOR_SET_QUANT_PARAMS( &src, quantizeParams );
        QNN_TENSOR_SET_IS_DYNAMIC_DIMENSIONS( &src, isDynamic );
        QnnImplTest qnn( nodeId, logger );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_OK, status );

        qnn.FreeQnnTensor( dst );

        MockC_MallocCtrl( 1 );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_NOMEM, status );

        MockC_MallocCtrl( 2 );
        status = qnn.DeepCopyQnnTensorInfo( &dst, &src );
        ASSERT_EQ( QC_STATUS_NOMEM, status );

        Qnn_Tensor_t *tensorWrappers;

        MockC_CallocCtrl( 1 );
        status = qnn.CopyTensorsInfo( &src, tensorWrappers, 1 );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        MockC_MallocCtrl( 1 );
        status = qnn.CopyTensorsInfo( &src, tensorWrappers, 1 );
        ASSERT_EQ( QC_STATUS_NOMEM, status );
    }

    {
        uint32_t dims[4] = { 1, 2, 3, 4 };
        Qnn_Tensor_t input = QNN_TENSOR_INIT, output = QNN_TENSOR_INIT;
        input.version = QNN_TENSOR_VERSION_1;
        QNN_TENSOR_SET_NAME( &input, "input" );
        QNN_TENSOR_SET_DIMENSIONS( &input, dims );
        QNN_TENSOR_SET_RANK( &input, 4 );
        output.version = QNN_TENSOR_VERSION_1;
        QNN_TENSOR_SET_NAME( &output, "output" );
        QNN_TENSOR_SET_DIMENSIONS( &output, dims );
        QNN_TENSOR_SET_RANK( &output, 4 );

        QnnSystemContext_GraphInfoV1_t graphInfoSrc;
        qnn_wrapper_api::GraphInfo_t graphInfoDst;

        graphInfoSrc.graphName = "TestGraphV1";
        graphInfoSrc.numGraphInputs = 1;
        graphInfoSrc.numGraphOutputs = 1;
        graphInfoSrc.graphInputs = &input;
        graphInfoSrc.graphOutputs = &output;

        QnnImplTest qnn( nodeId, logger );

        status = qnn.CopyGraphsInfoV1( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_OK, status );

        MockC_MallocCtrl( 1 );
        status = qnn.CopyGraphsInfoV1( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        MockC_CallocCtrl( 1 );
        status = qnn.CopyGraphsInfoV1( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        MockC_CallocCtrl( 2 );
        status = qnn.CopyGraphsInfoV1( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        graphInfoSrc.graphName = nullptr;
        status = qnn.CopyGraphsInfoV1( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_OK, status );
        graphInfoSrc.graphName = "TestGraphV1";

        graphInfoSrc.graphInputs = nullptr;
        status = qnn.CopyGraphsInfoV1( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_OK, status );

        graphInfoSrc.graphInputs = &input;
        graphInfoSrc.graphOutputs = nullptr;
        status = qnn.CopyGraphsInfoV1( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_OK, status );
        graphInfoSrc.graphOutputs = &output;

        QnnSystemContext_GraphInfo_t graphsInput;
        qnn_wrapper_api::GraphInfo_t **graphsInfo = nullptr;
        graphsInput.version = QNN_SYSTEM_CONTEXT_GRAPH_INFO_VERSION_1;
        graphsInput.graphInfoV1 = graphInfoSrc;

        status = qnn.CopyGraphsInfo( nullptr, 1, graphsInfo );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        status = qnn.CopyGraphsInfo( &graphsInput, 1, graphsInfo );
        ASSERT_EQ( QC_STATUS_OK, status );

        MockC_CallocCtrl( 1 );
        status = qnn.CopyGraphsInfo( &graphsInput, 1, graphsInfo );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        MockC_CallocCtrl( 2 );
        status = qnn.CopyGraphsInfo( &graphsInput, 1, graphsInfo );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        QnnSystemContext_GraphInfo_t graphsInputArr[2];
        graphsInputArr[0].version = QNN_SYSTEM_CONTEXT_GRAPH_INFO_VERSION_1;
        graphsInputArr[0].graphInfoV1 = graphInfoSrc;
        graphsInputArr[1].version = QNN_SYSTEM_CONTEXT_GRAPH_INFO_UNDEFINED;
        graphsInputArr[1].graphInfoV1 = graphInfoSrc;

        status = qnn.CopyGraphsInfo( graphsInputArr, 2, graphsInfo );
        ASSERT_EQ( QC_STATUS_UNSUPPORTED, status );

        graphInfoSrc.graphName = nullptr;
        graphsInputArr[0].graphInfoV1 = graphInfoSrc;
        status = qnn.CopyGraphsInfo( graphsInputArr, 2, graphsInfo );
        ASSERT_EQ( QC_STATUS_UNSUPPORTED, status );

        QnnSystemContext_BinaryInfo_t binaryInfo;
        uint32_t graphsCount = 0;

        binaryInfo.version = QNN_SYSTEM_CONTEXT_BINARY_INFO_VERSION_1;
        binaryInfo.contextBinaryInfoV1.numGraphs = 1;
        binaryInfo.contextBinaryInfoV1.graphs = &graphsInput;
        status = qnn.CopyMetadataToGraphsInfo( &binaryInfo, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_OK, status );

        binaryInfo.version = QNN_SYSTEM_CONTEXT_BINARY_INFO_VERSION_2;
        binaryInfo.contextBinaryInfoV2.numGraphs = 1;
        binaryInfo.contextBinaryInfoV2.graphs = &graphsInput;
        status = qnn.CopyMetadataToGraphsInfo( &binaryInfo, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_OK, status );

        binaryInfo.version = QNN_SYSTEM_CONTEXT_BINARY_INFO_VERSION_3;
        binaryInfo.contextBinaryInfoV3.numGraphs = 1;
        binaryInfo.contextBinaryInfoV3.graphs = &graphsInput;
        status = qnn.CopyMetadataToGraphsInfo( &binaryInfo, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_OK, status );

        binaryInfo.version = QNN_SYSTEM_CONTEXT_BINARY_INFO_UNDEFINED;
        status = qnn.CopyMetadataToGraphsInfo( &binaryInfo, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_UNSUPPORTED, status );

        status = qnn.CopyMetadataToGraphsInfo( nullptr, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        binaryInfo.version = QNN_SYSTEM_CONTEXT_BINARY_INFO_VERSION_1;
        binaryInfo.contextBinaryInfoV1.graphs = nullptr;
        status = qnn.CopyMetadataToGraphsInfo( &binaryInfo, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        binaryInfo.version = QNN_SYSTEM_CONTEXT_BINARY_INFO_VERSION_2;
        binaryInfo.contextBinaryInfoV2.graphs = nullptr;
        status = qnn.CopyMetadataToGraphsInfo( &binaryInfo, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        binaryInfo.version = QNN_SYSTEM_CONTEXT_BINARY_INFO_VERSION_3;
        binaryInfo.contextBinaryInfoV3.graphs = nullptr;
        status = qnn.CopyMetadataToGraphsInfo( &binaryInfo, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        MockC_CallocCtrl( 1 );
        binaryInfo.version = QNN_SYSTEM_CONTEXT_BINARY_INFO_VERSION_1;
        binaryInfo.contextBinaryInfoV1.numGraphs = 1;
        binaryInfo.contextBinaryInfoV1.graphs = &graphsInput;
        status = qnn.CopyMetadataToGraphsInfo( &binaryInfo, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        MockC_CallocCtrl( 1 );
        binaryInfo.version = QNN_SYSTEM_CONTEXT_BINARY_INFO_VERSION_2;
        binaryInfo.contextBinaryInfoV2.numGraphs = 1;
        binaryInfo.contextBinaryInfoV2.graphs = &graphsInput;
        status = qnn.CopyMetadataToGraphsInfo( &binaryInfo, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        MockC_CallocCtrl( 1 );
        binaryInfo.version = QNN_SYSTEM_CONTEXT_BINARY_INFO_VERSION_3;
        binaryInfo.contextBinaryInfoV3.numGraphs = 1;
        binaryInfo.contextBinaryInfoV3.graphs = &graphsInput;
        status = qnn.CopyMetadataToGraphsInfo( &binaryInfo, graphsInfo, graphsCount );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        uint32_t dims[4] = { 1, 2, 3, 4 };
        Qnn_Tensor_t input = QNN_TENSOR_INIT, output = QNN_TENSOR_INIT;
        input.version = QNN_TENSOR_VERSION_1;
        QNN_TENSOR_SET_NAME( &input, "input" );
        QNN_TENSOR_SET_DIMENSIONS( &input, dims );
        QNN_TENSOR_SET_RANK( &input, 4 );
        output.version = QNN_TENSOR_VERSION_1;
        QNN_TENSOR_SET_NAME( &output, "output" );
        QNN_TENSOR_SET_DIMENSIONS( &output, dims );
        QNN_TENSOR_SET_RANK( &output, 4 );

        QnnSystemContext_GraphInfoV3_t graphInfoSrc;
        qnn_wrapper_api::GraphInfo_t graphInfoDst;

        graphInfoSrc.graphName = "TestGraphV3";
        graphInfoSrc.numGraphInputs = 1;
        graphInfoSrc.numGraphOutputs = 1;
        graphInfoSrc.graphInputs = &input;
        graphInfoSrc.graphOutputs = &output;

        QnnImplTest qnn( nodeId, logger );

        status = qnn.CopyGraphsInfoV3( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_OK, status );

        MockC_MallocCtrl( 1 );
        status = qnn.CopyGraphsInfoV3( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        MockC_CallocCtrl( 1 );
        status = qnn.CopyGraphsInfoV3( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        MockC_CallocCtrl( 2 );
        status = qnn.CopyGraphsInfoV3( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        graphInfoSrc.graphName = nullptr;
        status = qnn.CopyGraphsInfoV3( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_OK, status );

        graphInfoSrc.graphInputs = nullptr;
        status = qnn.CopyGraphsInfoV3( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_OK, status );

        graphInfoSrc.graphInputs = &input;
        graphInfoSrc.graphOutputs = nullptr;
        status = qnn.CopyGraphsInfoV3( &graphInfoSrc, &graphInfoDst );
        ASSERT_EQ( QC_STATUS_OK, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        qnn_wrapper_api::GraphInfoPtr_t *graphsInfo[1] = { nullptr };
        status = qnn.FreeGraphsInfo( nullptr, 1 );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        status = qnn.FreeGraphsInfo( graphsInfo, 1 );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        QnnLog_Level_t level;

        level = qnn.GetQnnLogLevel( LOGGER_LEVEL_VERBOSE );
        ASSERT_EQ( level, QNN_LOG_LEVEL_VERBOSE );

        level = qnn.GetQnnLogLevel( LOGGER_LEVEL_DEBUG );
        ASSERT_EQ( level, QNN_LOG_LEVEL_DEBUG );

        level = qnn.GetQnnLogLevel( LOGGER_LEVEL_INFO );
        ASSERT_EQ( level, QNN_LOG_LEVEL_INFO );

        level = qnn.GetQnnLogLevel( LOGGER_LEVEL_ERROR );
        ASSERT_EQ( level, QNN_LOG_LEVEL_ERROR );

        level = qnn.GetQnnLogLevel( LOGGER_LEVEL_WARN );
        ASSERT_EQ( level, QNN_LOG_LEVEL_WARN );

        level = qnn.GetQnnLogLevel( LOGGER_LEVEL_MAX );
        ASSERT_EQ( level, QNN_LOG_LEVEL_WARN );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        uint32_t deviceId;

        deviceId = qnn.GetQnnDeviceId( QC_PROCESSOR_HTP0 );
        ASSERT_EQ( deviceId, 0 );

        deviceId = qnn.GetQnnDeviceId( QC_PROCESSOR_HTP1 );
        ASSERT_EQ( deviceId, 1 );

        deviceId = qnn.GetQnnDeviceId( QC_PROCESSOR_HTP2 );
        ASSERT_EQ( deviceId, 2 );

        deviceId = qnn.GetQnnDeviceId( QC_PROCESSOR_HTP3 );
        ASSERT_EQ( deviceId, 3 );

        deviceId = qnn.GetQnnDeviceId( QC_PROCESSOR_CPU );
        ASSERT_EQ( deviceId, 0 );

        deviceId = qnn.GetQnnDeviceId( QC_PROCESSOR_GPU );
        ASSERT_EQ( deviceId, 0 );

        deviceId = qnn.GetQnnDeviceId( QC_PROCESSOR_MAX );
        ASSERT_EQ( deviceId, UINT32_MAX );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        QnnImplConfig_t &cfg = qnn.GetConfig();
        cfg.loadType = QNN_LOAD_CONTEXT_BIN_FROM_FILE;
        cfg.processor = QC_PROCESSOR_HTP0;
        cfg.coreIds = { 0 };
        cfg.priority = QNN_PRIORITY_NORMAL;
        cfg.perfProfile = QNN_PERF_PROFILE_DEFAULT;
        std::vector<std::reference_wrapper<QCBufferDescriptorBase>> buffers;

        cfg.modelPath = "";
        status = qnn.Initialize( nullptr, buffers );
        ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, status );

        cfg.loadType = QNN_LOAD_CONTEXT_BIN_FROM_BUFFER;
        cfg.contextBufferId = 1;
        status = qnn.Initialize( nullptr, buffers );
        ASSERT_EQ( QC_STATUS_BAD_ARGUMENTS, status );

        cfg.modelPath = "data/centernet/program.bin";
        cfg.loadType = QNN_LOAD_CONTEXT_BIN_FROM_FILE;
        cfg.processor = QC_PROCESSOR_MAX;
        cfg.coreIds = { 0 };
        status = qnn.Initialize( nullptr, buffers );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        cfg.modelPath = "data/centernet/program.bin";
        cfg.loadType = QNN_LOAD_CONTEXT_BIN_FROM_FILE;
        cfg.processor = QC_PROCESSOR_HTP0;
        cfg.coreIds = { UINT32_MAX };
        status = qnn.Initialize( nullptr, buffers );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        status = qnn.CreateFromBinaryFile( "invalid_binary_file.bin" );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        size_t fileSize = 0;
        FILE *pFile = fopen( "data/centernet/program.bin", "rb" );
        ASSERT_NE( nullptr, pFile );
        fseek( pFile, 0, SEEK_END );
        fileSize = static_cast<uint32_t>( ftell( pFile ) );
        fclose( pFile );
        MockC_MallocCtrlSize( fileSize );
        status = qnn.CreateFromBinaryFile( "data/centernet/program.bin" );
        ASSERT_EQ( QC_STATUS_FAIL, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        QnnImplConfig_t &cfg = qnn.GetConfig();
        cfg.loadType = QNN_LOAD_CONTEXT_BIN_FROM_FILE;
        cfg.processor = QC_PROCESSOR_HTP0;
        cfg.coreIds = { 0 };
        cfg.priority = QNN_PRIORITY_NORMAL;
        cfg.perfProfile = QNN_PERF_PROFILE_DEFAULT;
        cfg.modelPath = "data/centernet/program.bin";
        std::vector<std::reference_wrapper<QCBufferDescriptorBase>> buffers;

        status = qnn.EnablePerf();
        ASSERT_EQ( QC_STATUS_BAD_STATE, status );

        status = qnn.DisablePerf();
        ASSERT_EQ( QC_STATUS_BAD_STATE, status );

        status = qnn.Initialize( nullptr, buffers );
        ASSERT_EQ( QC_STATUS_OK, status );

        status = qnn.DisablePerf();
        ASSERT_EQ( QC_STATUS_BAD_STATE, status );

        status = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_OK, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        QnnImplConfig_t &cfg = qnn.GetConfig();
        cfg.loadType = QNN_LOAD_CONTEXT_BIN_FROM_FILE;
        cfg.processor = QC_PROCESSOR_HTP0;
        cfg.coreIds = { 0 };
        cfg.priority = QNN_PRIORITY_NORMAL;
        cfg.perfProfile = QNN_PERF_PROFILE_DEFAULT;
        std::vector<std::reference_wrapper<QCBufferDescriptorBase>> buffers;

        cfg.modelPath = "data/centernet/program.bin";
        status = qnn.Initialize( nullptr, buffers );
        ASSERT_EQ( QC_STATUS_OK, status );

        cfg.perfProfile = QNN_PERF_PROFILE_MAX;
        status = qnn.SetHtpPerformanceMode();
        ASSERT_EQ( QC_STATUS_FAIL, status );

        MockC_CallocCtrl( 2 );
        status = qnn.CreateFromBinaryFile( cfg.modelPath );
        ASSERT_EQ( QC_STATUS_FAIL, status );

        status = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_OK, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        QnnImplConfig_t &cfg = qnn.GetConfig();

        cfg.processor = QC_PROCESSOR_HTP1;
        ASSERT_EQ( qnn.IsHtpProcessor(), true );

        cfg.processor = QC_PROCESSOR_HTP2;
        ASSERT_EQ( qnn.IsHtpProcessor(), true );

        cfg.processor = QC_PROCESSOR_HTP3;
        ASSERT_EQ( qnn.IsHtpProcessor(), true );

        cfg.processor = QC_PROCESSOR_CPU;
        ASSERT_EQ( qnn.IsHtpProcessor(), false );

        cfg.processor = static_cast<QCProcessorType_e>( -1 );
        ASSERT_EQ( qnn.IsHtpProcessor(), false );

        cfg.processor = QC_PROCESSOR_CPU;
        cfg.perfProfile = QNN_PERF_PROFILE_BURST;
        status = qnn.SetPerformanceMode();
        ASSERT_EQ( QC_STATUS_OK, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        NodeFrameDescriptor frameDesc( 10 );
        QnnImplTest::QnnNotifyFn( nullptr, { QNN_SUCCESS } );

        qnn.m_notifyParam.magic = 0;
        qnn.m_notifyParam.pFrameDesc = &frameDesc;
        QnnImplTest::QnnNotifyFn( &qnn.m_notifyParam, { QNN_SUCCESS } );

        qnn.m_notifyParam.magic = QNN_NOTIFY_MAGIC;
        qnn.m_notifyParam.pSelf = nullptr;
        QnnImplTest::QnnNotifyFn( &qnn.m_notifyParam, { QNN_SUCCESS } );

        qnn.m_notifyParam.magic = QNN_NOTIFY_MAGIC;
        qnn.m_notifyParam.pSelf = &qnn.qnn;
        QnnImplTest::QnnNotifyFn( &qnn.m_notifyParam, { QNN_SUCCESS } );

        qnn.m_notifyParam.magic = QNN_NOTIFY_MAGIC;
        qnn.m_notifyParam.pSelf = &qnn.qnn;
        QnnImplTest::QnnNotifyFn( &qnn.m_notifyParam, { QNN_MIN_ERROR_COMMON } );


        QnnImplConfig_t &cfg = qnn.GetConfig();
        cfg.loadType = QNN_LOAD_CONTEXT_BIN_FROM_FILE;
        cfg.processor = QC_PROCESSOR_HTP0;
        cfg.coreIds = { 0 };
        cfg.priority = QNN_PRIORITY_NORMAL;
        cfg.perfProfile = QNN_PERF_PROFILE_DEFAULT;
        cfg.modelPath = "data/centernet/program.bin";
        std::vector<std::reference_wrapper<QCBufferDescriptorBase>> buffers;

        status = qnn.Initialize( QnnImplTest::QnnEventCallBack, buffers );
        ASSERT_EQ( QC_STATUS_OK, status );

        qnn.m_notifyParam.magic = QNN_NOTIFY_MAGIC;
        qnn.m_notifyParam.pSelf = &qnn.qnn;
        QnnImplTest::QnnNotifyFn( &qnn.m_notifyParam, { QNN_MIN_ERROR_COMMON } );

        NodeFrameDescriptor frameDesc1( 1 );
        qnn.m_notifyParamH = qnn.m_notifyParam;
        qnn.m_notifyParamH.pFrameDesc = &frameDesc1;
        QnnImplTest::QnnNotifyFn( &qnn.m_notifyParamH, { QNN_MIN_ERROR_COMMON } );

        status = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_OK, status );
    }

    {
        QnnImplTest qnn( nodeId, logger );
        std::vector<Qnn_Tensor_t> outputTensors;
        status = qnn.GetOutputTensors( outputTensors );
        ASSERT_EQ( QC_STATUS_BAD_STATE, status );
    }
}

TEST_F( QnnTest, GetQnnFunctionPointersDllOpenFailed )
{
    // NOTE: do move libQnnHtp.so as libQnnHtp.so.bak and then recover it
    Initialize( "DLOPEN", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );
}

TEST_F( QnnTest, GetQnnSystemFunctionPointersDllOpenFailed )
{
    // NOTE: do move libQnnSystem.so as libQnnSystem.so.bak and then recover it
    Initialize( "DLOPEN", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );
}


TEST_F( QnnTest, MockQnnInterface )
{
    MockApi_ControlFnc_t MockApi_ControlFnc = MockQnn_GetControlFnc( "libQnnHtp.so" );
    ASSERT_NE( MockApi_ControlFnc, nullptr );
    Qnn_ErrorHandle_t qnnErrHandle = QNN_MIN_ERROR_COMMON;
    MockApi_ControlFnc( MOCK_API_QNN_GET_INTERFACE_PROVIDER, MOCK_CONTROL_API_RETURN,
                        &qnnErrHandle );
    Initialize( "MOCK0", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    QnnInterface_t **interfaceProviders{ nullptr };
    MockApi_ControlFnc( MOCK_API_QNN_GET_INTERFACE_PROVIDER, MOCK_CONTROL_API_OUT_PARAM0,
                        &interfaceProviders );
    Initialize( "MOCK1", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    uint32_t numProviders = 0;
    MockApi_ControlFnc( MOCK_API_QNN_GET_INTERFACE_PROVIDER, MOCK_CONTROL_API_OUT_PARAM1,
                        &numProviders );
    Initialize( "MOCK2", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_GET_INTERFACE_PROVIDER,
                        MOCK_CONTROL_API_OUT_PARAM0_DECREASE_MAJOR_VERSION, nullptr );
    Initialize( "MOCK3", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_GET_INTERFACE_PROVIDER,
                        MOCK_CONTROL_API_OUT_PARAM0_DECREASE_MINOR_VERSION, nullptr );
    Initialize( "MOCK4", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_LOG_CREATE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
    Initialize( "MOCK5", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_OK );
    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_OK, ret );

    MockApi_ControlFnc( MOCK_API_QNN_BACKEND_CREATE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
    Initialize( "MOCK6", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_BACKEND_GET_API_VERSION, MOCK_CONTROL_API_RETURN,
                        &qnnErrHandle );
    Initialize( "MOCK7", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_DEVICE_GET_PLATFORM_INFO, MOCK_CONTROL_API_RETURN,
                        &qnnErrHandle );
    Initialize( "MOCK8", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_DEVICE_GET_PLATFORM_INFO,
                        MOCK_CONTROL_API_OUT_PARAM0_SET_PLATFORM_INFO_VERSION_INVALID,
                        &qnnErrHandle );
    Initialize( "MOCK9", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_UNSUPPORTED );

    MockApi_ControlFnc( MOCK_API_QNN_DEVICE_GET_PLATFORM_INFO,
                        MOCK_CONTROL_API_OUT_PARAM0_SET_PLATFORM_INFO_NUM_DEVICE_0, &qnnErrHandle );
    Initialize( "MOCK10", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_DEVICE_CREATE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
    Initialize( "MOCK11", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_BACKEND_REGISTER_OP_PACKAGE, MOCK_CONTROL_API_RETURN,
                        &qnnErrHandle );
    SetupConfig( "MOCK12", "binary", "data/centernet/program.bin", "htp0" );
    std::vector<DataTree> udoPkgs;
    DataTree udt;
    udt.Set<std::string>( "udoLibPath", "libQnnAutoAiswOpPackage.so" );
    udt.Set<std::string>( "interfaceProvider", "AutoAiswOpPackageInterfaceProvider" );
    udoPkgs.push_back( udt );
    dt.Set( "static.udoPackages", udoPkgs );
    config.config = dt.Dump();
    ret = qnn.Initialize( config );
    ASSERT_EQ( ret, QC_STATUS_FAIL );


    MockApi_ControlFnc( MOCK_API_QNN_GET_INTERFACE_PROVIDER,
                        MOCK_CONTROL_API_OUT_PARAM0_SET_CONTEXT_CREATE_FROM_BINARY_INFO_NULL,
                        nullptr );
    Initialize( "MOCK13", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_GET_INTERFACE_PROVIDER,
                        MOCK_CONTROL_API_OUT_PARAM0_SET_GRAPH_RETRIEVE_NULL, nullptr );
    Initialize( "MOCK14", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_GRAPH_RETRIEVE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
    Initialize( "MOCK15", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    Initialize( "MOCK16", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_OK );
    AllocateBuffers();
    Start();
    MockApi_ControlFnc( MOCK_API_QNN_MEMORY_REGISTER, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
    ret = qnn.ProcessFrameDescriptor( *pFrameDesc );
    ASSERT_EQ( QC_STATUS_FAIL, ret );
    {
        QCNodeConfigIfs &cfgIfs = qnn.GetConfigurationIfs();
        DataTree dtp;
        dtp.Set<bool>( "dynamic.enablePerf", true );
        MockApi_ControlFnc( MOCK_API_QNN_PROFILE_CREATE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
        ret = cfgIfs.VerifyAndSet( dtp.Dump(), errors );
        ASSERT_EQ( QC_STATUS_FAIL, ret );

        ret = cfgIfs.VerifyAndSet( dtp.Dump(), errors );
        ASSERT_EQ( QC_STATUS_OK, ret );

        dtp.Set<bool>( "dynamic.enablePerf", false );
        MockApi_ControlFnc( MOCK_API_QNN_PROFILE_FREE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
        ret = cfgIfs.VerifyAndSet( dtp.Dump(), errors );
        ASSERT_EQ( QC_STATUS_FAIL, ret );

        ret = qnn.ProcessFrameDescriptor( *pFrameDesc );
        ASSERT_EQ( QC_STATUS_OK, ret );

        MockApi_ControlFnc( MOCK_API_QNN_PROFILE_GET_EVENTS, MOCK_CONTROL_API_RETURN,
                            &qnnErrHandle );
        Qnn_Perf_t perf = { 0, 0, 0, 0 };
        QCNodeMonitoringIfs &monitorIfs = qnn.GetMonitoringIfs();
        uint32_t size = sizeof( perf );
        ret = monitorIfs.Place( &perf, size );
        ASSERT_EQ( QC_STATUS_FAIL, ret );

        MockApi_ControlFnc( MOCK_API_QNN_PROFILE_GET_EVENT_DATA, MOCK_CONTROL_API_RETURN,
                            &qnnErrHandle );
        ret = monitorIfs.Place( &perf, size );
        ASSERT_EQ( QC_STATUS_OK, ret );
    }
    Stop();
    MockApi_ControlFnc( MOCK_API_QNN_PROFILE_FREE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_FAIL, ret );

    {
        Init( "MOCK17", "binary", "data/centernet/program.bin", "htp0" );
        Start();
        Execute();
        Stop();
        MockApi_ControlFnc( MOCK_API_QNN_MEMORY_DEREGISTER, MOCK_CONTROL_API_RETURN,
                            &qnnErrHandle );
        ret = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_FAIL, ret );
    }

    {
        Init( "MOCK18", "binary", "data/centernet/program.bin", "htp0" );
        MockApi_ControlFnc( MOCK_API_QNN_CONTEXT_FREE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
        ret = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_FAIL, ret );
    }

    {
        Init( "MOCK19", "binary", "data/centernet/program.bin", "htp0" );
        MockApi_ControlFnc( MOCK_API_QNN_DEVICE_FREE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
        ret = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_FAIL, ret );
    }

    {
        Init( "MOCK20", "binary", "data/centernet/program.bin", "htp0" );
        MockApi_ControlFnc( MOCK_API_QNN_DEVICE_FREE_PLATFORM_INFO, MOCK_CONTROL_API_RETURN,
                            &qnnErrHandle );
        ret = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_FAIL, ret );
    }

    {
        Init( "MOCK21", "binary", "data/centernet/program.bin", "htp0" );
        MockApi_ControlFnc( MOCK_API_QNN_BACKEND_FREE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
        ret = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_FAIL, ret );
    }

    {
        Init( "MOCK22", "binary", "data/centernet/program.bin", "htp0" );
        MockApi_ControlFnc( MOCK_API_QNN_LOG_FREE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
        ret = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_OK, ret );
    }

    {
        size_t fileSize = 0;
        FILE *pFile = fopen( "data/centernet/program.bin", "rb" );
        ASSERT_NE( nullptr, pFile );
        fseek( pFile, 0, SEEK_END );
        fileSize = static_cast<uint32_t>( ftell( pFile ) );
        fclose( pFile );
        MockC_FreadCtrlSize( fileSize );
        Initialize( "MOCK23", "binary", "data/centernet/program.bin", "htp0" );
        ASSERT_EQ( ret, QC_STATUS_FAIL );
    }

    {
        Initialize( "MOCK24", "binary", "data/centernet/program.bin", "htp0", "QNN", 0, "burst" );
        ASSERT_EQ( ret, QC_STATUS_OK );
        MockApi_ControlFnc( MOCK_API_QNN_INFRAS_DESTROY_POWER_CONFIG_ID, MOCK_CONTROL_API_RETURN,
                            &qnnErrHandle );
        ret = qnn.DeInitialize();
        ASSERT_EQ( QC_STATUS_FAIL, ret );
    }

    {
        MockApi_ControlFnc( MOCK_API_QNN_DEVICE_GET_INFRAS, MOCK_CONTROL_API_RETURN,
                            &qnnErrHandle );
        Initialize( "MOCK25", "binary", "data/centernet/program.bin", "htp0", "QNN", 0, "burst" );
        ASSERT_EQ( ret, QC_STATUS_FAIL );
    }

    {
        MockApi_ControlFnc( MOCK_API_QNN_INFRAS_CREAT_POWER_CONFIG_ID, MOCK_CONTROL_API_RETURN,
                            &qnnErrHandle );
        Initialize( "MOCK26", "binary", "data/centernet/program.bin", "htp0", "QNN", 0, "burst" );
        ASSERT_EQ( ret, QC_STATUS_FAIL );
    }

    {
        MockApi_ControlFnc( MOCK_API_QNN_INFRAS_SET_POWER_CONFIG_ID, MOCK_CONTROL_API_RETURN,
                            &qnnErrHandle );
        Initialize( "MOCK27", "binary", "data/centernet/program.bin", "htp0", "QNN", 0, "burst" );
        ASSERT_EQ( ret, QC_STATUS_FAIL );
    }
}

TEST_F( QnnTest, MockQnnSystemInterface )
{
    MockQnnSystemApi_ControlFnc_t MockQnnSystemApi_ControlFnc =
            MockQnnSystem_GetControlFnc( "libQnnSystem.so" );
    ASSERT_NE( MockQnnSystemApi_ControlFnc, nullptr );
    Qnn_ErrorHandle_t qnnErrHandle = QNN_MIN_ERROR_COMMON;
    MockQnnSystemApi_ControlFnc( MOCK_QNN_SYSTEM_API_QNN_GET_INTERFACE_PROVIDER,
                                 MOCK_QNN_SYSTEM_CONTROL_API_RETURN, &qnnErrHandle );
    Initialize( "MOCK0", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    QnnInterface_t **interfaceProviders{ nullptr };
    MockQnnSystemApi_ControlFnc( MOCK_QNN_SYSTEM_API_QNN_GET_INTERFACE_PROVIDER,
                                 MOCK_QNN_SYSTEM_CONTROL_API_OUT_PARAM0, &interfaceProviders );
    Initialize( "MOCK1", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    uint32_t numProviders = 0;
    MockQnnSystemApi_ControlFnc( MOCK_QNN_SYSTEM_API_QNN_GET_INTERFACE_PROVIDER,
                                 MOCK_QNN_SYSTEM_CONTROL_API_OUT_PARAM1, &numProviders );
    Initialize( "MOCK2", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockQnnSystemApi_ControlFnc( MOCK_QNN_SYSTEM_API_QNN_GET_INTERFACE_PROVIDER,
                                 MOCK_QNN_SYSTEM_CONTROL_API_OUT_PARAM0_DECREASE_MAJOR_VERSION,
                                 nullptr );
    Initialize( "MOCK3", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockQnnSystemApi_ControlFnc( MOCK_QNN_SYSTEM_API_QNN_GET_INTERFACE_PROVIDER,
                                 MOCK_QNN_SYSTEM_CONTROL_API_OUT_PARAM0_DECREASE_MINOR_VERSION,
                                 nullptr );
    Initialize( "MOCK4", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );
}

TEST_F( QnnTest, MockQnnSystemInterface2 )
{
    MockQnnSystemApi_ControlFnc_t MockQnnSystemApi_ControlFnc =
            MockQnnSystem_GetControlFnc( "libQnnSystem.so" );
    ASSERT_NE( MockQnnSystemApi_ControlFnc, nullptr );
    Qnn_ErrorHandle_t qnnErrHandle = QNN_MIN_ERROR_COMMON;

    MockQnnSystemApi_ControlFnc(
            MOCK_QNN_SYSTEM_API_QNN_GET_INTERFACE_PROVIDER,
            MOCK_QNN_SYSTEM_CONTROL_API_OUT_PARAM0_SET_SYSTEM_CONTEXT_CREATE_NULLPTR, nullptr );
    Initialize( "MOCK5", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockQnnSystemApi_ControlFnc(
            MOCK_QNN_SYSTEM_API_QNN_GET_INTERFACE_PROVIDER,
            MOCK_QNN_SYSTEM_CONTROL_API_OUT_PARAM0_SET_SYSTEM_CONTEXT_GET_BINARY_INFO_NULLPTR,
            nullptr );
    Initialize( "MOCK6", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockQnnSystemApi_ControlFnc(
            MOCK_QNN_SYSTEM_API_QNN_GET_INTERFACE_PROVIDER,
            MOCK_QNN_SYSTEM_CONTROL_API_OUT_PARAM0_SET_SYSTEM_CONTEXT_FREE_NULLPTR, nullptr );
    Initialize( "MOCK7", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockQnnSystemApi_ControlFnc( MOCK_QNN_SYSTEM_API_QNN_SYSTEM_CONTEXT_CREATE,
                                 MOCK_QNN_SYSTEM_CONTROL_API_RETURN, &qnnErrHandle );
    Initialize( "MOCK8", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );


    MockQnnSystemApi_ControlFnc( MOCK_QNN_SYSTEM_API_QNN_SYSTEM_CONTEXT_FREE,
                                 MOCK_QNN_SYSTEM_CONTROL_API_RETURN, &qnnErrHandle );
    Initialize( "MOCK9", "binary", "data/centernet/program.bin", "htp0" );
    ASSERT_EQ( ret, QC_STATUS_OK );
    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_FAIL, ret );
}

TEST_F( QnnTest, MockQnnAddModel )
{
    MockApi_ControlFnc_t MockApi_ControlFnc = MockQnn_GetControlFnc( "libQnnCpu.so" );
    ASSERT_NE( MockApi_ControlFnc, nullptr );
    MockAddModelApi_ControlFnc_t MockAddModelApi_Control =
            MockAddModel_GetControlFnc( "lib/libQnnAddModelMock.so" );
    ASSERT_NE( MockAddModelApi_Control, nullptr );

    Initialize( "MOCK-ADDMODEL", "library", "lib/libQnnAddModelMock.so", "cpu" );
    ASSERT_EQ( ret, QC_STATUS_OK );
    AllocateBuffers();
    Start();
    Execute();
    Stop();
    Deinit();

    qnn_wrapper_api::ModelError_t err = qnn_wrapper_api::ModelError_t::MODEL_UNKNOWN_ERROR;

    MockAddModelApi_Control( MOCK_ADD_MODEL_API_COMPOSE_GRAPH, MOCK_ADD_MODEL_CONTROL_API_RETURN,
                             &err );
    Initialize( "MOCK-ADDMODEL", "library", "lib/libQnnAddModelMock.so", "cpu" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    uint32_t numGraphsInfo = 3;
    MockAddModelApi_Control( MOCK_ADD_MODEL_API_COMPOSE_GRAPH,
                             MOCK_ADD_MODEL_CONTROL_API_OUT_PARAM1, &numGraphsInfo );
    Initialize( "MOCK-ADDMODEL", "library", "lib/libQnnAddModelMock.so", "cpu" );
    ASSERT_EQ( ret, QC_STATUS_UNSUPPORTED );

    Qnn_ErrorHandle_t qnnErrHandle = QNN_MIN_ERROR_COMMON;

    MockApi_ControlFnc( MOCK_API_QNN_CONTEXT_CREATE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
    Initialize( "MOCK-ADDMODEL", "library", "lib/libQnnAddModelMock.so", "cpu" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );

    MockApi_ControlFnc( MOCK_API_QNN_GRAPH_FINALIZE, MOCK_CONTROL_API_RETURN, &qnnErrHandle );
    Initialize( "MOCK-ADDMODEL", "library", "lib/libQnnAddModelMock.so", "cpu" );
    ASSERT_EQ( ret, QC_STATUS_FAIL );
}

/*
 * Force the QnnImpl allocation in the Qnn constructor to fail (new(std::nothrow)
 * returns nullptr) and verify the node is left in a bad state: GetState() reports
 * QC_OBJECT_STATE_ERROR and every other API returns QC_STATUS_NOMEM instead of
 * dereferencing a null m_pQnnImpl. MockC_MallocCtrlSize targets exactly the
 * sizeof(QnnImpl) allocation, so unrelated allocations are unaffected.
 */
TEST( QNN, ImplAllocFailBadState )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::string errors;

    /* Arm the C mock so the operator-new backing malloc of size sizeof(QnnImpl)
     * returns nullptr. new(std::nothrow) then yields nullptr without throwing. */
    MockC_MallocCtrlSize( sizeof( QnnImpl ) );

    Qnn qnn;

    /* The one-shot size trigger consumed itself; make sure it is cleared so the
     * rest of this test (and later tests) allocate normally. */
    MockC_MallocCtrlSize( 0 );

    ASSERT_EQ( QC_OBJECT_STATE_ERROR, qnn.GetState() );

    QCNodeInit_t config;
    ret = qnn.Initialize( config );
    ASSERT_EQ( QC_STATUS_NOMEM, ret );

    ret = qnn.Start();
    ASSERT_EQ( QC_STATUS_NOMEM, ret );

    ret = qnn.Stop();
    ASSERT_EQ( QC_STATUS_NOMEM, ret );

    ret = qnn.DeInitialize();
    ASSERT_EQ( QC_STATUS_NOMEM, ret );

    NodeFrameDescriptor frameDesc( 1 );
    ret = qnn.ProcessFrameDescriptor( frameDesc );
    ASSERT_EQ( QC_STATUS_NOMEM, ret );
}


// ================================================================
// GetFastRpcDomainId unit tests (x86 with QC_TARGET_SOC=8797)
// remote_system_request: qmock cdsprpc (NSP→ids 10..13, HPASS→ids 20..22)
// Mock controls: MockRemoteSystemRequest_* (QnnFastrpcStubs.cpp, static linked)
// Calloc fail: MockC_MallocCtrlSizeAndCount
// ================================================================
#if defined( QC_TARGET_SOC ) && ( QC_TARGET_SOC == 8797 )
#include "MockCLib.hpp"
#include "remote.h"

extern "C"
{
    void MockRemoteSystemRequest_SetReturnCode( int errCode );
    void MockRemoteSystemRequest_SetNumDomains( int n );
    void MockRemoteSystemRequest_SetFailSecondCall();
    void MockRemoteSystemRequest_SetOverrideDomainType( int domainType );
    void MockRemoteSystemRequest_SetOverrideDomainID( int baseId );
    void MockRemoteSystemRequest_Reset();
}

class GetFastRpcDomainIdTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        MockRemoteSystemRequest_Reset();
        MockC_ClearAll();
        m_impl = new QnnImplTest( m_nodeId, m_logger );
    }
    void TearDown() override
    {
        delete m_impl;
        m_impl = nullptr;
        MockRemoteSystemRequest_Reset();
        MockC_ClearAll();
    }
    void SetProcessor( QCProcessorType_e proc, uint32_t coreId = 0 )
    {
        m_impl->GetConfig().processor = proc;
        m_impl->GetConfig().coreIds = { coreId };
    }
    QCNodeID_t m_nodeId;
    Logger m_logger;
    QnnImplTest *m_impl = nullptr;
};


/* first remote_system_request call returns error */
TEST_F( GetFastRpcDomainIdTest, FirstCallFail )
{
    SetProcessor( QC_PROCESSOR_HTP0 );
    MockRemoteSystemRequest_SetReturnCode( -1 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 0, domainId ) );
    ASSERT_EQ( -1, domainId );
}

/* second remote_system_request call (populate) fails; first call (count) succeeds */
TEST_F( GetFastRpcDomainIdTest, SecondCallFail )
{
    SetProcessor( QC_PROCESSOR_HTP0 );
    MockRemoteSystemRequest_SetFailSecondCall();
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 0, domainId ) );
    ASSERT_EQ( -1, domainId );
}


/* HTP0 + NSP qmock: success, coreId=0 → domains[0].id = 10 */
TEST_F( GetFastRpcDomainIdTest, HTP0_NSP_Match )
{
    SetProcessor( QC_PROCESSOR_HTP0, 0 );
    MockRemoteSystemRequest_SetOverrideDomainID( 100 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_OK, m_impl->GetFastRpcDomainId( 0, domainId ) );
    ASSERT_EQ( 100, domainId );
}

/* HTP0 coreId=3 → domains[3].id = 13 */
TEST_F( GetFastRpcDomainIdTest, HTP0_NSP_CoreId3 )
{
    SetProcessor( QC_PROCESSOR_HTP0, 3 );
    MockRemoteSystemRequest_SetOverrideDomainID( 100 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_OK, m_impl->GetFastRpcDomainId( 3, domainId ) );
    ASSERT_EQ( 103, domainId );   // baseId + coreId = 100 + 3
}

/* HTP0 coreId=4 >= num_domains=4 → else → FAIL */
TEST_F( GetFastRpcDomainIdTest, HTP0_CoreIdOutOfRange )
{
    SetProcessor( QC_PROCESSOR_HTP0, 4 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 4, domainId ) );
}

/* HTP0 with num_domains overridden to 0 → calloc(0) returns null → FAIL */
TEST_F( GetFastRpcDomainIdTest, HTP0_NSP_NumDomainsZero )
{
    SetProcessor( QC_PROCESSOR_HTP0, 0 );
    MockRemoteSystemRequest_SetNumDomains( 0 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 0, domainId ) );
}

/* HTP1 + HPASS qmock: success, domains[0].id = 20 */
TEST_F( GetFastRpcDomainIdTest, HTP1_HPASS_Match )
{
    SetProcessor( QC_PROCESSOR_HTP1 );
    MockRemoteSystemRequest_SetOverrideDomainID( 200 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_OK, m_impl->GetFastRpcDomainId( 0, domainId ) );
    ASSERT_EQ( 200, domainId );   // domains[0].id = baseId + 0
}

/* HTP1 num_domains overridden to 0 → 0 < 0 false → else → FAIL */
TEST_F( GetFastRpcDomainIdTest, HTP1_ZeroDomains )
{
    SetProcessor( QC_PROCESSOR_HTP1 );
    MockRemoteSystemRequest_SetNumDomains( 0 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 0, domainId ) );
}

/* HTP2 + HPASS qmock: success, domains[1].id = 21 */
TEST_F( GetFastRpcDomainIdTest, HTP2_HPASS_Match )
{
    SetProcessor( QC_PROCESSOR_HTP2 );
    MockRemoteSystemRequest_SetOverrideDomainID( 200 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_OK, m_impl->GetFastRpcDomainId( 0, domainId ) );
    ASSERT_EQ( 201, domainId );   // domains[1].id = baseId + 1
}

/* HTP2 num_domains overridden to 1 → 1 < 1 false → else → FAIL */
TEST_F( GetFastRpcDomainIdTest, HTP2_InsufficientDomains )
{
    SetProcessor( QC_PROCESSOR_HTP2 );
    MockRemoteSystemRequest_SetNumDomains( 1 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 0, domainId ) );
}

/* HTP3 + HPASS qmock: success, domains[2].id = 22 */
TEST_F( GetFastRpcDomainIdTest, HTP3_HPASS_Match )
{
    SetProcessor( QC_PROCESSOR_HTP3 );
    MockRemoteSystemRequest_SetOverrideDomainID( 200 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_OK, m_impl->GetFastRpcDomainId( 0, domainId ) );
    ASSERT_EQ( 202, domainId );   // domains[2].id = baseId + 2
}

/* HTP3 num_domains overridden to 2 → 2 < 2 false → else → FAIL */
TEST_F( GetFastRpcDomainIdTest, HTP3_InsufficientDomains )
{
    SetProcessor( QC_PROCESSOR_HTP3 );
    MockRemoteSystemRequest_SetNumDomains( 2 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 0, domainId ) );
}

/* else branch: HTP0 coreId out of range (99 >= 4) → else → FAIL */
TEST_F( GetFastRpcDomainIdTest, ElseBranch )
{
    SetProcessor( QC_PROCESSOR_HTP0, 99 );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 99, domainId ) );
}


/* calloc(num_domains, sizeof(fastrpc_domain)) returns null.
 * MockC_MallocCtrlSizeAndCount intercepts the malloc(n*sizeof(fastrpc_domain))
 * that calloc calls internally. NSP returns 4 domains so size = 4*sizeof(fastrpc_domain).
 * Covers: nullptr == req.sys.domains True branch (line 1838). */
TEST_F( GetFastRpcDomainIdTest, CallocFail )
{
    SetProcessor( QC_PROCESSOR_HTP0 );
    // MockC_CallocCtrlSize fires when calloc(nitems, size) where nitems*size equals the given
    // total. NSP qmock returns 4 domains, so calloc(4, sizeof(fastrpc_domain)) =
    // 4*sizeof(fastrpc_domain).
    MockC_CallocCtrlSize( 4 * sizeof( fastrpc_domain ) );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 0, domainId ) );
    ASSERT_EQ( -1, domainId );
    MockC_ClearAll();
}

/* HTP1 with NSP domain type returned (not HPASS) → HPASS == domains[0].type False → else FAIL
 * Covers: condition (HPASS == req.sys.domains[0].type) = False */
TEST_F( GetFastRpcDomainIdTest, HTP1_WrongDomainType )
{
    SetProcessor( QC_PROCESSOR_HTP1 );
    MockRemoteSystemRequest_SetOverrideDomainType( (int) NSP );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 0, domainId ) );
    ASSERT_EQ( -1, domainId );
}

/* HTP2 with NSP domain type returned → HPASS == domains[1].type False → else FAIL
 * Covers: condition (HPASS == req.sys.domains[1].type) = False */
TEST_F( GetFastRpcDomainIdTest, HTP2_WrongDomainType )
{
    SetProcessor( QC_PROCESSOR_HTP2 );
    MockRemoteSystemRequest_SetOverrideDomainType( (int) NSP );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 0, domainId ) );
    ASSERT_EQ( -1, domainId );
}

/* HTP3 with NSP domain type returned → HPASS == domains[2].type False → else FAIL
 * Covers: condition (HPASS == req.sys.domains[2].type) = False */
TEST_F( GetFastRpcDomainIdTest, HTP3_WrongDomainType )
{
    SetProcessor( QC_PROCESSOR_HTP3 );
    MockRemoteSystemRequest_SetOverrideDomainType( (int) NSP );
    int domainId = -1;
    ASSERT_EQ( QC_STATUS_FAIL, m_impl->GetFastRpcDomainId( 0, domainId ) );
    ASSERT_EQ( -1, domainId );
}


/* Initialize error path: GetFastRpcDomainId fails → status = QC_STATUS_FAIL
 * Covers QnnImpl.cpp:1471-1474 (GetFastRpcDomainId error handling in Initialize) */
TEST_F( GetFastRpcDomainIdTest, InitializeGetDomainIdFail )
{
    SetProcessor( QC_PROCESSOR_HTP0 );
    // Arm before Initialize so the first remote_system_request inside
    // GetFastRpcDomainId (called at the start of Initialize) returns error.
    MockRemoteSystemRequest_SetReturnCode( -1 );

    QnnImplConfig_t &cfg = m_impl->GetConfig();
    cfg.loadType = QNN_LOAD_CONTEXT_BIN_FROM_FILE;
    cfg.modelPath = "data/centernet/program.bin";

    std::vector<std::reference_wrapper<QCBufferDescriptorBase>> buffers;
    QCStatus_e ret = m_impl->Initialize( nullptr, buffers );
    ASSERT_EQ( QC_STATUS_FAIL, ret );
}

#endif   // QC_TARGET_SOC == 8797


#ifndef GTEST_QCNODE
#if __CTC__
extern "C" void ctc_append_all( void );
#endif

int main( int argc, char **argv )
{
    ::testing::InitGoogleTest( &argc, argv );
    int nVal = RUN_ALL_TESTS();
#if __CTC__
    ctc_append_all();
#endif
    return nVal;
}


#endif   // GTEST_QCNODE
