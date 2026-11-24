// Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
// SPDX-License-Identifier: BSD-3-Clause-Clear

#include "QC/sample/SampleQnn.hpp"


namespace QC
{
namespace sample
{

static void Split( std::vector<std::string> &splitString, const std::string &tokenizedString,
                   const char separator )
{
    splitString.clear();
    std::istringstream tokenizedStringStream( tokenizedString );
    while ( !tokenizedStringStream.eof() )
    {
        std::string value;
        getline( tokenizedStringStream, value, separator );
        if ( !value.empty() )
        {
            splitString.push_back( value );
        }
    }
}

void SampleQnn::EventCallback( const QCNodeEventInfo_t &info )
{
    std::lock_guard<std::mutex> lock( m_asyncLock );
    if ( QC_STATUS_OK == info.status )
    {
        m_asyncResult = 0;
    }
    else
    {
        m_asyncResult = 0xdeadbeef; /* TODO: */
    }
    m_bAsyncDone = true;
    m_condVar.notify_one();
}

SampleQnn::SampleQnn() {}
SampleQnn::~SampleQnn() {}

#ifdef QC_ENABLE_HS
std::function<void( const std::uint32_t *, std::size_t )> SampleQnn::GetRunnableCallback()
{
    m_bOrchestratorEnabled = true;
    return std::bind( &SampleQnn::RunnableCallback, this, std::placeholders::_1,
                      std::placeholders::_2 );
}

void SampleQnn::RunnableCallback( const std::uint32_t *rids, std::size_t count )
{
    Execute();
}
#endif

QCStatus_e SampleQnn::ParseConfig( SampleConfig_t &config )
{
    QCStatus_e ret = QC_STATUS_OK;

    auto imageConvertTypeStr = Get( config, "image_convert", "default" );
    if ( "default" == imageConvertTypeStr )
    {
        m_imageConvertType = SAMPLE_QNN_IMAGE_CONVERT_DEFAULT;
    }
    else if ( "gray" == imageConvertTypeStr )
    {
        m_imageConvertType = SAMPLE_QNN_IMAGE_CONVERT_GRAY;
    }
    else if ( "chroma_first" == imageConvertTypeStr )
    {
        m_imageConvertType = SAMPLE_QNN_IMAGE_CONVERT_CHROMA_FIRST;
    }
    else
    {
        QC_ERROR( "invalid image_convert\n" );
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    m_poolSize = Get( config, "pool_size", 4 );
    if ( 0 == m_poolSize )
    {
        QC_ERROR( "invalid pool_size = %d\n", m_poolSize );
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    bool bCache = Get( config, "cache", true );
    if ( false == bCache )
    {
        m_bufferCache = QC_CACHEABLE_NON;
    }
    else
    {
        m_bufferCache = QC_CACHEABLE;
    }

    m_bAsync = Get( config, "async", false );

    m_inputTopicName = Get( config, "input_topic", "" );
    if ( "" == m_inputTopicName )
    {
        QC_ERROR( "no input topic\n" );
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    m_outputTopicName = Get( config, "output_topic", "" );
    if ( "" == m_outputTopicName )
    {
        QC_ERROR( "no output topic\n" );
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    m_modelInOutInfoTopicName = Get( config, "model_io_info_topic", "" );

    m_bLatest = Get( config, "latest", true );
    m_queueDepth = Get( config, "queue_depth", (uint32_t) 2 );

    std::vector<DataTree> udoPkgs;
    std::string opPackagePathsStr = Get( config, "udo", "" );
    if ( "" != opPackagePathsStr )
    {
        std::vector<std::string> opPackagePaths;
        Split( opPackagePaths, opPackagePathsStr, ',' );

        for ( int i = 0; i < opPackagePaths.size(); ++i )
        {
            DataTree dt;
            std::vector<std::string> opPackage;
            Split( opPackage, opPackagePaths[i], ':' );
            if ( opPackage.size() != 2 )
            {
                QC_ERROR( "invalid opPackage params: %s\n", opPackagePaths[i].c_str() );
                ret = QC_STATUS_BAD_ARGUMENTS;
                break;
            }
            QC_INFO( "opPackage params %d, udoLibPath: %s, interfaceProvider: %s\n", i,
                     opPackage[0].c_str(), opPackage[1].c_str() );
            dt.Set<std::string>( "udoLibPath", opPackage[0].c_str() );
            dt.Set<std::string>( "interfaceProvider", opPackage[1].c_str() );
            udoPkgs.push_back( dt );
        }
    }

    m_coreIds = Get( config, "core_ids", std::vector<uint32_t>( { 0u } ) );

    DataTree dt;
    dt.Set<std::string>( "name", m_name );
    dt.Set<uint32_t>( "id", m_nodeId.id );
    dt.Set<std::string>( "type", "QNN" );
    dt.Set<std::string>( "modelPath", Get( config, "model_path", "" ) );
    dt.Set<std::string>( "loadType", Get( config, "load_type", "binary" ) );
    dt.Set<std::string>( "processorType", Get( config, "processor", "htp0" ) );
    dt.Set<uint32_t>( "coreIds", m_coreIds );
    dt.Set<std::string>( "executeMode", m_bAsync ? "async" : "sync" );
    dt.Set( "udoPackages", udoPkgs );
    dt.Set<std::string>( "perfProfile", Get( config, "perf_profile", "burst" ) );
    dt.Set<std::string>( "priority", Get( config, "priority", "normal" ) );
    dt.Set<bool>( "weightSharingEnabled", Get( config, "weight_sharing_enabled", false ) );
    dt.Set<bool>( "extendedUdma", Get( config, "extended_udma", false ) );
    m_dataTree.Set( "static", dt );
    m_processor = Get( config, "processor", QC_PROCESSOR_HTP0 );
    m_rsmPriority = Get( config, "rsm_priority", SampleIF::kDefaultRsmPriority );
    m_rsmTimeoutUs = Get( config, "rsm_timeout", SampleIF::kDefaultRsmTimeoutUs );
    m_rsmDurationUs = Get( config, "rsm_duration", SampleIF::kDefaultRsmDurationUs );

    return ret;
}

QCStatus_e SampleQnn::ConvertDtToInfo( DataTree &dt, TensorInfo_t &info )
{
    QCStatus_e ret = QC_STATUS_OK;
    std::vector<uint32_t> dims = dt.Get<uint32_t>( "dims", std::vector<uint32_t>( {} ) );

    info.name = dt.Get<std::string>( "name", "" );
    info.quantOffset = dt.Get<int32_t>( "quantOffset", 0 );
    info.quantScale = dt.Get<float>( "quantScale", 1.0f );

    if ( dims.size() <= QC_NUM_TENSOR_DIMS )
    {
        info.properties.numDims = dims.size();
        std::copy( dims.begin(), dims.end(), info.properties.dims );
    }
    else
    {
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    info.properties.tensorType = dt.GetTensorType( "type", QC_TENSOR_TYPE_MAX );
    if ( QC_TENSOR_TYPE_MAX == info.properties.tensorType )
    {
        ret = QC_STATUS_BAD_ARGUMENTS;
    }

    return ret;
}


QCStatus_e SampleQnn::Init( std::string name, SampleConfig_t &config )
{
    QCStatus_e ret = QC_STATUS_OK;

    ret = SampleIF::Init( name, QC_NODE_TYPE_QNN );
    if ( QC_STATUS_OK == ret )
    {
        ret = ParseConfig( config );
    }

    if ( QC_STATUS_OK == ret )
    {
        ret = SampleIF::Init( m_processor, m_coreIds );
    }

    if ( QC_STATUS_OK == ret )
    {
        m_nodeCfg.config = m_dataTree.Dump();
        if ( true == m_bAsync )
        {
            using std::placeholders::_1;
            m_nodeCfg.callback = std::bind( &SampleQnn::EventCallback, this, _1 );
        }
        ret = m_qnn.Initialize( m_nodeCfg );
    }

    if ( QC_STATUS_OK == ret )
    {
        QCNodeConfigIfs &cfgIfs = m_qnn.GetConfigurationIfs();
        std::string options;
        ret = cfgIfs.GetOptions( options );
        DataTree optionsDt;
        std::vector<DataTree> inputDts;
        std::vector<DataTree> outputDts;
        std::string errors;
        if ( QC_STATUS_OK == ret )
        {
            ret = optionsDt.Load( options, errors );
        }
        if ( QC_STATUS_OK == ret )
        {
            ret = optionsDt.Get( "model.inputs", inputDts );
        }
        if ( QC_STATUS_OK == ret )
        {
            ret = optionsDt.Get( "model.outputs", outputDts );
        }
        if ( QC_STATUS_OK == ret )
        {
            for ( auto &inDt : inputDts )
            {
                TensorInfo_t info;
                ret = ConvertDtToInfo( inDt, info );
                if ( QC_STATUS_OK == ret )
                {
                    m_inputsInfo.push_back( info );
                }
                else
                {
                    break;
                }
            }
        }

        if ( QC_STATUS_OK == ret )
        {
            for ( auto &outDt : outputDts )
            {
                TensorInfo_t info;
                ret = ConvertDtToInfo( outDt, info );
                if ( QC_STATUS_OK == ret )
                {
                    m_outputsInfo.push_back( info );
                }
                else
                {
                    break;
                }
            }
        }
    }

    const size_t outputNum = m_outputsInfo.size();

    if ( QC_STATUS_OK == ret )
    {
        m_tensorPools.resize( outputNum );

        size_t index = 0;
        for ( int i = 0; i < outputNum; ++i )
        {
            TensorProps_t tensorProps = m_outputsInfo[i].properties;
            tensorProps.cache = m_bufferCache;
            ret = m_tensorPools[index].Init( "Qnn." + name + "." + std::to_string( index ),
                                             m_nodeId, LOGGER_LEVEL_INFO, m_poolSize, tensorProps );
            index += 1;
            if ( QC_STATUS_OK != ret )
            {
                break;
            }
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( true == m_bAsync )
        {
            m_pFrameDescPool = new ( std::nothrow ) NodeFrameDescriptorPool(
                    m_poolSize, m_inputsInfo.size() + m_outputsInfo.size() + 1 );
            if ( nullptr == m_pFrameDescPool )
            {
                QC_ERROR( "Allocate Frame Descriptor Node Pool failed" );
                ret = QC_STATUS_NOMEM;
            }
        }
    }

    if ( QC_STATUS_OK == ret )
    {
        ret = m_sub.Init( name, m_inputTopicName, m_queueDepth, m_bLatest );
    }

    if ( QC_STATUS_OK == ret )
    {
        ret = m_pub.Init( name, m_outputTopicName );
    }

    if ( QC_STATUS_OK == ret )
    {
        if ( "" != m_modelInOutInfoTopicName )
        {
            ret = m_modelInOutInfoPub.Init( name, m_modelInOutInfoTopicName );
        }
    }

    return ret;
}

QCStatus_e SampleQnn::Start()
{
    QCStatus_e ret = QC_STATUS_OK;
    ModelInOutInfo_t ioInfo;
    if ( "" != m_modelInOutInfoTopicName )
    {
        ioInfo.inputs = m_inputsInfo;
        ioInfo.outputs = m_outputsInfo;
        m_modelInOutInfoPub.Publish( ioInfo );
    }

    ret = m_qnn.Start();
    if ( QC_STATUS_OK == ret )
    {
        m_stop = false;
#ifdef QC_ENABLE_HS
        if ( !m_bOrchestratorEnabled )
        {
#endif
            m_thread = std::thread( &SampleQnn::ThreadMain, this );
#ifdef QC_ENABLE_HS
        }
#endif
    }

    return ret;
}

void SampleQnn::Execute()
{
    QCStatus_e ret;

    NodeFrameDescriptor frameDesc( m_inputsInfo.size() + m_outputsInfo.size() + 1 );

    DataFrames_t frames;
    uint32_t timeout = 1000;
#ifdef QC_ENABLE_HS
    if ( m_bOrchestratorEnabled )
    {
        timeout = 0;
    }
#endif
    ret = m_sub.Receive( frames, timeout );
    if ( QC_STATUS_OK == ret )
    {
        QC_DEBUG( "receive frameId %" PRIu64 ", timestamp %" PRIu64 "\n", frames.FrameId( 0 ),
                  frames.Timestamp( 0 ) );
        m_frameId = frames.FrameId( 0 );
        std::vector<std::shared_ptr<SharedBuffer_t>> outputBuffers;
        uint32_t globalIdx = 0;
        frameDesc.Clear();
        for ( auto &frame : frames.frames )
        {
            std::shared_ptr<SharedBuffer_t> sbuf = frame.buffer;
            QCBufferDescriptorBase_t &buffer = frame.GetBuffer();
            if ( QC_BUFFER_TYPE_IMAGE == buffer.type )
            {
                const ImageDescriptor_t *pImage = dynamic_cast<ImageDescriptor_t *>( &buffer );
                if ( nullptr != pImage )
                {
                    if ( ( QC_IMAGE_FORMAT_NV12 == pImage->format ) ||
                         ( QC_IMAGE_FORMAT_P010 == pImage->format ) )
                    {
                        ret = pImage->ImageToTensor( sbuf->luma, sbuf->chroma );
                        if ( QC_STATUS_OK == ret )
                        {
                            if ( SAMPLE_QNN_IMAGE_CONVERT_DEFAULT == m_imageConvertType )
                            {
                                ret = frameDesc.SetBuffer( globalIdx, sbuf->luma );
                                globalIdx++;
                                if ( QC_STATUS_OK == ret )
                                {
                                    ret = frameDesc.SetBuffer( globalIdx, sbuf->chroma );
                                    globalIdx++;
                                }
                                if ( QC_STATUS_OK != ret )
                                {
                                    QC_ERROR( "QNN FrameDesc SetBuffer failed: ret=%d", ret );
                                }
                            }
                            else if ( SAMPLE_QNN_IMAGE_CONVERT_GRAY == m_imageConvertType )
                            {
                                ret = frameDesc.SetBuffer( globalIdx, sbuf->luma );
                                globalIdx++;
                                if ( QC_STATUS_OK != ret )
                                {
                                    QC_ERROR( "QNN FrameDesc SetBuffer failed: ret=%d", ret );
                                }
                            }
                            else
                            {
                                ret = frameDesc.SetBuffer( globalIdx, sbuf->chroma );
                                globalIdx++;
                                if ( QC_STATUS_OK == ret )
                                {
                                    ret = frameDesc.SetBuffer( globalIdx, sbuf->luma );
                                    globalIdx++;
                                }
                                if ( QC_STATUS_OK != ret )
                                {
                                    QC_ERROR( "QNN FrameDesc SetBuffer failed: ret=%d", ret );
                                }
                            }
                        }
                    }
                    else
                    {
                        ret = pImage->ImageToTensor( sbuf->luma );
                        if ( QC_STATUS_OK == ret )
                        {
                            ret = frameDesc.SetBuffer( globalIdx, sbuf->luma );
                            globalIdx++;
                            if ( QC_STATUS_OK != ret )
                            {
                                QC_ERROR( "QNN FrameDesc SetBuffer failed: ret=%d", ret );
                            }
                        }
                    }
                }
                else
                {
                    QC_ERROR( "QNN get invalid image descriptor" );
                    ret = QC_STATUS_INVALID_BUF;
                }
            }
            else
            {
                ret = frameDesc.SetBuffer( globalIdx, buffer );
                if ( QC_STATUS_OK != ret )
                {
                    QC_ERROR( "QNN FrameDesc SetBuffer failed: ret=%d", ret );
                }
                globalIdx++;
            }
            if ( QC_STATUS_OK != ret )
            { /* only possible has error for image */
                QC_ERROR( "QNN failed to do image to tensor convert for frameId %" PRIu64
                          ": ret = %d",
                          frames.FrameId( 0 ), ret );
                break;
            }
        }

        for ( size_t i = 0; ( i < m_outputsInfo.size() ) && ( QC_STATUS_OK == ret ); i++ )
        {
            std::shared_ptr<SharedBuffer_t> buffer = m_tensorPools[i].Get();
            if ( nullptr != buffer )
            {
                ret = frameDesc.SetBuffer( globalIdx, buffer->buffer );
                if ( QC_STATUS_OK != ret )
                {
                    QC_ERROR( "QNN FrameDesc SetBuffer failed: ret=%d", ret );
                }
                globalIdx++;
                outputBuffers.push_back( buffer );
            }
            else
            {
                ret = QC_STATUS_NOMEM;
            }
        }

        if ( QC_STATUS_OK == ret )
        {
            ret = SampleIF::Lock();
            if ( QC_STATUS_OK == ret )
            {
                PROFILER_BEGIN();
                if ( true == m_bAsync )
                {
                    {
                        std::lock_guard<std::mutex> asyncLock( m_asyncLock );
                        m_asyncResult = 0xdeadbeef;
                        m_bAsyncDone = false;
                    }
                    QCReturn<QCFrameDescriptorNodeIfs> result = m_pFrameDescPool->Get();
                    if ( QC_STATUS_OK == result.status )
                    {
                        QCFrameDescriptorNodeIfs &fd = result.obj;
                        fd = frameDesc;
                        ret = m_qnn.ProcessFrameDescriptor( fd );
                        if ( QC_STATUS_OK == ret )
                        {
                            std::unique_lock<std::mutex> lock( m_asyncLock );
                            bool bDone = m_condVar.wait_for( lock, std::chrono::milliseconds( 1000 ),
                                                             [this] { return m_bAsyncDone; } );
                            if ( false == bDone )
                            {
                                QC_ERROR( "QNN Async Execute timeout for %" PRIu64,
                                          frames.FrameId( 0 ) );
                                ret = QC_STATUS_TIMEOUT;
                            }
                            else if ( 0 != m_asyncResult )
                            {
                                QC_ERROR( "QNN Async Execute failed for %" PRIu64 " : %" PRIu64,
                                          frames.FrameId( 0 ), m_asyncResult );
                                ret = QC_STATUS_FAIL;
                            }
                        }
                        m_pFrameDescPool->Put( fd );
                    }
                }
                else
                {
                    ret = m_qnn.ProcessFrameDescriptor( frameDesc );
                }
                if ( QC_STATUS_OK == ret )
                {
                    PROFILER_END();
                }
                else
                {
                    QC_ERROR( "QNN Execute failed for %" PRIu64 " : %d", frames.FrameId( 0 ), ret );
                }
                (void) SampleIF::Unlock();
            }
        }
        if ( QC_STATUS_OK == ret )
        {
            DataFrames_t outTensors;
            size_t index = 0;
            for ( auto &buffer : outputBuffers )
            {
                DataFrame_t tensor;
                tensor.buffer = buffer;
                tensor.frameId = frames.FrameId( 0 );
                tensor.timestamp = frames.Timestamp( 0 );
                tensor.name = m_outputsInfo[index].name;
                tensor.quantScale = m_outputsInfo[index].quantScale;
                tensor.quantOffset = m_outputsInfo[index].quantOffset;
                outTensors.Add( tensor );
                index++;
            }
            m_pub.Publish( outTensors );
        }
        else
        {
            QC_ERROR( "QNN Execute failed for frameId %" PRIu64 ": ret = %d", frames.FrameId( 0 ),
                      ret );
        }
    }
#ifdef QC_ENABLE_HS
    else if ( m_bOrchestratorEnabled )
    {
        QC_ERROR( "QNN receive failed : %d after %" PRIu64, ret, m_frameId );
    }
#endif
}

void SampleQnn::ThreadMain()
{
    while ( false == m_stop )
    {
        Execute();
    }
}

QCStatus_e SampleQnn::Stop()
{
    QCStatus_e ret = QC_STATUS_OK;

    m_stop = true;
#ifdef QC_ENABLE_HS
    if ( !m_bOrchestratorEnabled )
    {
#endif
        if ( m_thread.joinable() )
        {
            m_thread.join();
        }
#ifdef QC_ENABLE_HS
    }
#endif

    ret = m_qnn.Stop();
    PROFILER_SHOW();

    return ret;
}

QCStatus_e SampleQnn::Deinit()
{
    QCStatus_e ret = QC_STATUS_OK;

    ret = m_qnn.DeInitialize();
    if ( nullptr != m_pFrameDescPool )
    {
        delete m_pFrameDescPool;
        m_pFrameDescPool = nullptr;
    }
    if ( QC_STATUS_OK == ret )
    {
        ret = SampleIF::Deinit();
    }

    return ret;
}

const uint32_t SampleQnn::GetVersion() const
{
    return QCNODE_QNN_VERSION;
}

REGISTER_SAMPLE( Qnn, SampleQnn );

}   // namespace sample
}   // namespace QC
