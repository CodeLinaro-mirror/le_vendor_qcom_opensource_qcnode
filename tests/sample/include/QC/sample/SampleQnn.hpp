// Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
// SPDX-License-Identifier: BSD-3-Clause-Clear


#ifndef QC_SAMPLE_QNN_HPP
#define QC_SAMPLE_QNN_HPP

#include "NodeFrameDescriptorPool.hpp"
#include "QC/Node/QNN.hpp"
#include "QC/sample/SampleIF.hpp"

#include <deque>

namespace QC
{
namespace sample
{
using namespace QC::Node;

/// @brief qcnode::sample::SampleQnn
///
/// SampleQnn that to demonstate how to use the QC Node Qnn
class SampleQnn : public SampleIF
{
public:
    SampleQnn();
    ~SampleQnn();

    /// @brief Initialize the QC Node Qnn
    /// @param name the sample unique instance name
    /// @param config the sample config key value map
    /// @return QC_STATUS_OK on success, others on failure
    QCStatus_e Init( std::string name, SampleConfig_t &config );

    /// @brief Start the QC Node Qnn
    /// @return QC_STATUS_OK on success, others on failure
    QCStatus_e Start();

    /// @brief Stop the QC Node Qnn
    /// @return QC_STATUS_OK on success, others on failure
    QCStatus_e Stop();

    /// @brief deinitialize the QC Node Qnn
    /// @return QC_STATUS_OK on success, others on failure
    QCStatus_e Deinit();

#ifdef QC_ENABLE_HS
    /// @brief Get the runnable callback for HeteroScheduler
    /// @return The runnable callback function
    std::function<void( const std::uint32_t *, std::size_t )> GetRunnableCallback() override;
#endif

    /**
     * @brief Retrieves the version identifier of the Node QNN.
     */
    const uint32_t GetVersion() const;

private:
    QCStatus_e ParseConfig( SampleConfig_t &config );
    void ThreadMain();
    void Execute();

    QCStatus_e ConvertDtToInfo( DataTree &dt, TensorInfo_t &info );

#ifdef QC_ENABLE_HS
    void RunnableCallback( const std::uint32_t *rids, std::size_t count );
#endif

    void EventCallback( const QCNodeEventInfo_t &info );

private:
    typedef enum
    {
        SAMPLE_QNN_IMAGE_CONVERT_DEFAULT,
        SAMPLE_QNN_IMAGE_CONVERT_GRAY,
        SAMPLE_QNN_IMAGE_CONVERT_CHROMA_FIRST,
    } SampleQnnImageConvertType_e;

private:
    SampleQnnImageConvertType_e m_imageConvertType = SAMPLE_QNN_IMAGE_CONVERT_DEFAULT;
    uint32_t m_poolSize = 4;
    QCAllocationCache_e m_bufferCache = QC_CACHEABLE;
    bool m_bAsync = false;
    std::condition_variable m_condVar;
    /* guards m_asyncResult/m_bAsyncDone; the callback may run inline inside
     * ProcessFrameDescriptor() (e.g. QNN CPU sync fallback), before the wait starts */
    std::mutex m_asyncLock;
    bool m_bAsyncDone = false;

    std::string m_inputTopicName;
    std::string m_outputTopicName;
    std::string m_modelInOutInfoTopicName;
    bool m_bLatest = true;
    uint32_t m_queueDepth = 2;

    std::string m_modelPath;
    std::thread m_thread;
    bool m_stop;

    std::vector<TensorInfo_t> m_inputsInfo;
    std::vector<TensorInfo_t> m_outputsInfo;

    std::deque<SharedBufferPool> m_tensorPools;

    DataSubscriber<DataFrames_t> m_sub;
    DataPublisher<DataFrames_t> m_pub;
    DataPublisher<ModelInOutInfo_t> m_modelInOutInfoPub;

    DataTree m_dataTree;
    QCNodeInit_t m_nodeCfg;
    Qnn m_qnn;
    uint64_t m_asyncResult;
    QCProcessorType_e m_processor;
    std::vector<uint32_t> m_coreIds = { 0u };

    NodeFrameDescriptorPool *m_pFrameDescPool = nullptr;
    uint64_t m_frameId = 0; /* track current processed frame Id */
};   // class SampleQnn

}   // namespace sample
}   // namespace QC

#endif   // QC_SAMPLE_QNN_HPP
