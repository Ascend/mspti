/*
 * -------------------------------------------------------------------------
 * This file is part of the MindStudio project.
 * Copyright (c) 2025 Huawei Technologies Co.,Ltd.
 *
 * MindStudio is licensed under Mulan PSL v2.
 * You can use this software according to the terms and conditions of the Mulan PSL v2.
 * You may obtain a copy of Mulan PSL v2 at:
 *
 *          http://license.coscl.org.cn/MulanPSL2
 *
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
 * EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
 * MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
 * See the Mulan PSL v2 for more details.
 * -------------------------------------------------------------------------
 */

#include "csrc/common/context_manager.h"

#include <chrono>

#include "csrc/activity/ascend/reporter/external_correlation_reporter.h"
#include "csrc/common/config.h"
#include "csrc/common/inject/driver_inject.h"
#include "csrc/common/plog_manager.h"
#include "csrc/common/shutdown_flag.h"
#include "csrc/common/utils.h"

namespace Mspti
{
namespace Common
{
constexpr int64_t SYNC_HOST_TERM_SECONDS = 7;
constexpr uint64_t ERR_FREQ = 0;
constexpr uint32_t DEVICE_ID_SHIFT = 48;
constexpr uint32_t STREAM_ID_SHIFT = 32;

void TimeSnapshot::Store(const DevTimeInfo &info)
{
    const uint64_t seq = seq_.load(std::memory_order_relaxed);
    seq_.store(seq + 1ULL, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    freq_.store(info.freq, std::memory_order_relaxed);
    startRealTime_.store(info.startRealTime, std::memory_order_relaxed);
    startSysCnt_.store(info.startSysCnt, std::memory_order_relaxed);
    startMonotonicRawNs_.store(info.startMonotonicRawNs, std::memory_order_relaxed);
    seq_.store(seq + 2ULL, std::memory_order_release);
}

bool TimeSnapshot::Load(DevTimeInfo &info) const
{
    constexpr uint32_t MAX_RETRIES = 1024;
    for (uint32_t retry = 0; retry < MAX_RETRIES; ++retry)
    {
        const uint64_t seq1 = seq_.load(std::memory_order_acquire);
        if (UNLIKELY(seq1 == 0ULL))
        {
            return false;
        }
        if (UNLIKELY((seq1 & 1ULL) != 0ULL))
        {
            std::this_thread::yield();
            continue;
        }
        DevTimeInfo tmp;
        tmp.freq = freq_.load(std::memory_order_relaxed);
        tmp.startRealTime = startRealTime_.load(std::memory_order_relaxed);
        tmp.startSysCnt = startSysCnt_.load(std::memory_order_relaxed);
        tmp.startMonotonicRawNs = startMonotonicRawNs_.load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (seq1 == seq_.load(std::memory_order_relaxed))
        {
            info = tmp;
            return true;
        }
    }
    return false;
}

ContextManager *ContextManager::GetInstance()
{
    static ContextManager instance;
    return &instance;
}

static int64_t GetDrvVersion(uint32_t deviceId)
{
    constexpr int64_t ERR_VERSION = -1;
    int64_t version = 0;
    DrvError ret = HalGetDeviceInfo(deviceId, DRV_MODULE_TYPE_SYSTEM, DRV_INFO_TYPE_VERSION, &version);
    return (ret == DRV_ERROR_NONE) ? version : ERR_VERSION;
}

static PlatformType GetChipTypeImpl(uint32_t deviceId)
{
    int64_t versionInfo = GetDrvVersion(deviceId);
    if (UNLIKELY(versionInfo < 0))
    {
        MSPTI_LOGE("Call GetDrvVersion failed, deviceId: %u.", deviceId);
        return PlatformType::END_TYPE;
    }
    uint32_t chipId = ((static_cast<uint64_t>(versionInfo) >> 8) & 0xff);
    if (UNLIKELY(chipId >= static_cast<uint32_t>(PlatformType::END_TYPE)))
    {
        MSPTI_LOGE("Get Chip Type failed, deviceId: %u.", deviceId);
        return PlatformType::END_TYPE;
    }
    return static_cast<PlatformType>(chipId);
}

static uint64_t GetDevFreq(uint32_t device)
{
    constexpr uint64_t DEFAULT_FREQ = 50;
    static const std::unordered_map<PlatformType, uint64_t> FREQ_MAP = {{PlatformType::CHIP_910B, 50},
                                                                        {PlatformType::CHIP_310B, 50},
                                                                        {PlatformType::CHIP_V6, 1000},
                                                                        {PlatformType::CHIP_V6_2_0, 1000}};
    int64_t freq = 0;
    DrvError ret = HalGetDeviceInfo(device, DRV_MODULE_TYPE_SYSTEM, DRV_INFO_TYPE_DEV_OSC_FREQUE, &freq);
    if (UNLIKELY(ret != DRV_ERROR_NONE))
    {
        auto platform = GetChipTypeImpl(device);
        auto iter = FREQ_MAP.find(platform);
        uint64_t defaultFreq = (iter == FREQ_MAP.end()) ? DEFAULT_FREQ : iter->second;
        MSPTI_LOGW("Get Device: %u osc freq failed. use default freq: %lu", device, defaultFreq);
        return defaultFreq;
    }
    return freq;
}

static uint64_t GetHostFreq()
{
    int64_t freq = 0;
    DrvError ret = HalGetDeviceInfo(0, DRV_MODULE_TYPE_SYSTEM, DRV_INFO_TYPE_HOST_OSC_FREQUE, &freq);
    return (ret == DRV_ERROR_NONE) ? freq : ERR_FREQ;
}

static bool IsHostFreqEnabledImpl()
{
    int32_t apiVersion = 0;
    constexpr int32_t SUPPORT_OSC_FREQ_API_VERSION = 0x071905;  // 支持获取host freq的驱动版本号
    if (halGetAPIVersion(&apiVersion) != DRV_ERROR_NONE)
    {
        return false;
    }
    return apiVersion >= SUPPORT_OSC_FREQ_API_VERSION ? (GetHostFreq() > ERR_FREQ) : false;
}

static uint64_t GetDevStartSysCnt(uint32_t device)
{
    constexpr uint64_t ERR_SYSCNT = 0;
    int64_t syscnt = 0;
    DrvError ret = HalGetDeviceInfo(device, DRV_MODULE_TYPE_SYSTEM, DRV_INFO_TYPE_SYS_COUNT, &syscnt);
    return (ret == DRV_ERROR_NONE) ? static_cast<uint64_t>(syscnt) : ERR_SYSCNT;
}

void ContextManager::InitDeviceTimeInfo(uint32_t deviceId)
{
    static constexpr uint32_t AVE_NUM = 2;
    if (UNLIKELY(deviceId >= devTimeSnapshots_.size()))
    {
        MSPTI_LOGW("Device id: %u is out of range.", deviceId);
        return;
    }
    DevTimeInfo devInfo{};
    devInfo.freq = GetDevFreq(deviceId);
    auto t1 = GetCurrentHostRealTimeNs();
    devInfo.startSysCnt = GetDevStartSysCnt(deviceId);
    auto t2 = GetCurrentHostRealTimeNs();
    devInfo.startRealTime = (t2 + t1) / AVE_NUM;

    std::lock_guard<std::mutex> writerLock(timeWriterMtx_);
    devTimeSnapshots_[deviceId].Store(devInfo);
}

bool ContextManager::IsHostFreqEnabled()
{
    static bool flag = IsHostFreqEnabledImpl();
    return flag;
}

void ContextManager::InitHostTimeInfo()
{
    static constexpr uint32_t AVE_NUM = 2;
    DevTimeInfo curHostTimeInfo{};
    if (!IsHostFreqEnabled())
    {
        auto t1 = Mspti::Common::Utils::GetClockMonotonicRawNs();
        auto t2 = Mspti::Common::Utils::GetClockMonotonicRawNs();
        curHostTimeInfo.startMonotonicRawNs = (t2 + t1) / AVE_NUM;
    }
    else
    {
        curHostTimeInfo.freq = GetHostFreq();
        curHostTimeInfo.startSysCnt = Mspti::Common::Utils::GetHostSysCnt();
    }
    auto t1 = GetCurrentHostRealTimeNs();
    auto t2 = GetCurrentHostRealTimeNs();
    curHostTimeInfo.startRealTime = (t2 + t1) / AVE_NUM;
    std::lock_guard<std::mutex> writerLock(timeWriterMtx_);
    hostTimeSnapshot_.Store(curHostTimeInfo);
}

uint64_t ContextManager::GetDeviceRealTime(uint32_t deviceId, uint64_t sysCnt)
{
    DevTimeInfo devTimeInfo{};
    if (!GetDeviceTimeInfo(deviceId, devTimeInfo))
    {
        return sysCnt;
    }
    return ConvertCounterToRealTime(sysCnt, devTimeInfo);
}

std::vector<uint64_t> ContextManager::GetDeviceRealTime(uint32_t deviceId, const std::vector<uint64_t> &sysCnts)
{
    DevTimeInfo devTimeInfo{};
    if (!GetDeviceTimeInfo(deviceId, devTimeInfo))
    {
        return sysCnts;
    }
    std::vector<uint64_t> ans(sysCnts.size());
    for (size_t i = 0; i < sysCnts.size(); i++)
    {
        ans[i] = ConvertCounterToRealTime(sysCnts[i], devTimeInfo);
    }
    return ans;
}

void ContextManager::GetDeviceRealTime(uint32_t deviceId, uint64_t &start, uint64_t &end)
{
    DevTimeInfo devTimeInfo{};
    if (!GetDeviceTimeInfo(deviceId, devTimeInfo))
    {
        return;
    }
    start = ConvertCounterToRealTime(start, devTimeInfo);
    end = ConvertCounterToRealTime(end, devTimeInfo);
}

uint64_t ContextManager::GetHostRealTime(uint64_t sysCnt)
{
    DevTimeInfo hostTime{};
    if (!GetHostTimeInfo(hostTime))
    {
        return sysCnt;
    }
    return ConvertCounterToRealTime(sysCnt, hostTime);
}

uint64_t ContextManager::ConvertMonotonicCounterToRealTime(uint64_t timestamp, const DevTimeInfo &devTimeInfo)
{
    int64_t diff = static_cast<int64_t>(timestamp) - static_cast<int64_t>(devTimeInfo.startMonotonicRawNs);
    return diff + static_cast<int64_t>(devTimeInfo.startRealTime);
}

uint64_t ContextManager::ConvertSysCntToRealTime(uint64_t sysCnt, const DevTimeInfo &devTimeInfo)
{
    if (UNLIKELY(devTimeInfo.freq == ERR_FREQ))
    {
        return sysCnt;
    }
    int64_t delta = static_cast<int64_t>(sysCnt) - static_cast<int64_t>(devTimeInfo.startSysCnt);
    return (delta / static_cast<int64_t>(devTimeInfo.freq)) * MSTONS +
           (delta % static_cast<int64_t>(devTimeInfo.freq) * MSTONS) / static_cast<int64_t>(devTimeInfo.freq) +
           static_cast<int64_t>(devTimeInfo.startRealTime);
}

uint64_t ContextManager::ConvertCounterToRealTime(uint64_t sysCnt, const DevTimeInfo &devTimeInfo)
{
    return (devTimeInfo.freq == ERR_FREQ) ? ConvertMonotonicCounterToRealTime(sysCnt, devTimeInfo)
                                          : ConvertSysCntToRealTime(sysCnt, devTimeInfo);
}

uint64_t ContextManager::GetHostTimeStampNs()
{
    std::call_once(hostTimeInfoInitFlag_, [this] { InitHostTimeInfo(); });
    return IsHostFreqEnabled() ? GetHostRealTime(Common::Utils::GetHostSysCnt()) : GetCurrentHostRealTimeNs();
}

uint64_t ContextManager::GetHostSysCnt()
{
    return IsHostFreqEnabled() ? Common::Utils::GetHostSysCnt() : Common::Utils::GetClockMonotonicRawNs();
}

msptiResult ContextManager::SetTimestampCallback(msptiTimestampCallbackFunc funcTimestamp)
{
    if (UNLIKELY(funcTimestamp == nullptr))
    {
        return MSPTI_ERROR_INVALID_PARAMETER;
    }
    timestampCallback_.store(funcTimestamp);
    InitHostTimeInfo();
    return MSPTI_SUCCESS;
}

msptiTimestampCallbackFunc ContextManager::GetTimestampCallback()
{
    return timestampCallback_.load(std::memory_order_relaxed);
}

inline uint64_t ContextManager::GetCurrentHostRealTimeNs()
{
    auto callback = timestampCallback_.load(std::memory_order_relaxed);
    return (callback != nullptr ? callback() : Common::Utils::GetClockRealTimeNs());
}

PlatformType ContextManager::GetChipType(uint32_t deviceId)
{
    if (UNLIKELY(deviceId >= deviceInfoCache_.size()))
    {
        return PlatformType::END_TYPE;
    }
    auto &contextInfo = deviceInfoCache_[deviceId];
    std::call_once(contextInfo.flag,
                   [&contextInfo, deviceId] { contextInfo.platformType = GetChipTypeImpl(deviceId); });
    return contextInfo.platformType;
}

bool ContextManager::IsChipV6(uint32_t deviceId)
{
    const auto chipType = GetChipType(deviceId);
    return chipType == PlatformType::CHIP_V6 || chipType == PlatformType::CHIP_V6_2_0;
}

uint64_t ContextManager::GetCorrelationId(uint32_t threadId)
{
    uint32_t tid = (threadId > 0 ? threadId : Common::Utils::GetTid());
    uint64_t ans = MSPTI_INVALID_CORRELATION_ID;
    threadCorrelationIdInfo_.Find(tid, ans);
    return ans;
}

uint64_t ContextManager::UpdateAndReportCorrelationId(uint32_t tid)
{
    // Keep the same fallback as GetCorrelationId(0): an unspecified thread
    // refers to the current caller, never to a persistent thread-0 entry.
    uint32_t sourceTid = (tid > 0 ? tid : Common::Utils::GetTid());
    uint64_t correlationId = correlationId_.fetch_add(1);
    Mspti::Reporter::ExternalCorrelationReporter::GetInstance()->ReportExternalCorrelationId(correlationId, sourceTid);
    auto guard = threadCorrelationIdInfo_.GetGuard(sourceTid);
    auto ans = guard->UnSafeFind(sourceTid);
    if (!ans.second)
    {
        guard->UnSafeInsert(sourceTid, correlationId);
    }
    else
    {
        ans.first->second = correlationId;
    }
    return correlationId;
}

uint64_t ContextManager::UpdateAndReportCorrelationId()
{
    uint32_t tid = Common::Utils::GetTid();
    return UpdateAndReportCorrelationId(tid);
}

void ContextManager::Run()
{
    while (!Common::IsShuttingDown())
    {
        std::unique_lock<std::mutex> lock(cv_mutex_);
        cv_.wait_for(lock, std::chrono::seconds(SYNC_HOST_TERM_SECONDS),
                     [this] { return isQuit_.load() || Common::IsShuttingDown(); });
        if (isQuit_ || Common::IsShuttingDown())
        {
            break;
        }
        const auto devices = GetValidDevices();
        for (auto device : devices)
        {
            InitDeviceTimeInfo(device);
        }
        InitHostTimeInfo();
    }
}

void ContextManager::AddDevice(uint32_t deviceId)
{
    std::lock_guard<std::mutex> lk(devicesMtx_);
    devices_.insert(deviceId);
}

void ContextManager::RemoveDevice(uint32_t deviceId)
{
    std::lock_guard<std::mutex> lk(devicesMtx_);
    devices_.erase(deviceId);
}

std::unordered_set<uint32_t> ContextManager::GetValidDevices()
{
    std::lock_guard<std::mutex> lk(devicesMtx_);
    return devices_;
}

msptiResult ContextManager::StartSyncTime()
{
    MSPTI_LOGI("ContextManager thread StartSyncTime");
    if (UNLIKELY(Common::IsShuttingDown()))
    {
        MSPTI_LOGW("Skip StartSyncTime while shutting down");
        return MSPTI_SUCCESS;
    }
    if (!t_.joinable())
    {
        isQuit_ = false;
        t_ = std::thread(&ContextManager::Run, this);
    }
    return MSPTI_SUCCESS;
}

msptiResult ContextManager::StopSyncTime()
{
    MSPTI_LOGI("ContextManager thread StopSyncTime");
    if (t_.joinable())
    {
        {
            std::unique_lock<std::mutex> lck(cv_mutex_);
            isQuit_.store(true);
            cv_.notify_one();
        }
        t_.join();
    }
    return MSPTI_SUCCESS;
}

ContextManager::~ContextManager()
{
    Common::SetShuttingDown(true);
    StopSyncTime();
}

bool ContextManager::GetHostTimeInfo(DevTimeInfo &devTimeInfo) { return hostTimeSnapshot_.Load(devTimeInfo); }

bool ContextManager::GetDeviceTimeInfo(uint32_t deviceId, DevTimeInfo &devTimeInfo)
{
    if (deviceId < devTimeSnapshots_.size())
    {
        // Validate before overwriting caller data.
        DevTimeInfo snapshot;
        if (UNLIKELY(!devTimeSnapshots_[deviceId].Load(snapshot) || snapshot.freq == ERR_FREQ))
        {
            return false;
        }
        devTimeInfo = snapshot;
        return true;
    }
    // Hot path: avoid logging on out-of-range ids.
    return false;
}

uint64_t ContextManager::EncodeDstKey(uint16_t deviceId, uint16_t streamId, uint32_t taskId)
{
    if (GetInstance()->IsChipV6(deviceId))
    {
        streamId = 0;
    }
    return (static_cast<uint64_t>(deviceId) << DEVICE_ID_SHIFT) | (static_cast<uint64_t>(streamId) << STREAM_ID_SHIFT) |
           (static_cast<uint64_t>(taskId));
}

std::tuple<uint16_t, uint16_t, uint32_t> ContextManager::DecodeDstKey(uint64_t key)
{
    return std::make_tuple(static_cast<uint16_t>(key >> DEVICE_ID_SHIFT), static_cast<uint16_t>(key >> STREAM_ID_SHIFT),
                           static_cast<uint32_t>(key));
}
}  // namespace Common
}  // namespace Mspti
