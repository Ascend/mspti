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

#include "csrc/activity/ascend/parser/hccl_reporter.h"

#include <cinttypes>

#include "csrc/activity/activity_manager.h"
#include "csrc/activity/ascend/parser/hccl_calculator.h"
#include "csrc/common/plog_manager.h"
#include "csrc/common/shutdown_flag.h"
#include "csrc/common/utils.h"
#include "securec.h"

namespace Mspti
{
namespace Parser
{

std::unordered_map<std::string, std::string> HcclReporter::commNameCache_;  // 缓存通信域名称，用于延长生命周期
std::unordered_map<uint64_t, std::shared_ptr<HcclOpDesc>> HcclReporter::markId2HcclOp_;

HcclReporter* HcclReporter::GetInstance()
{
    static HcclReporter instance;
    return &instance;
}

HcclReporter::~HcclReporter() { Common::SetShuttingDown(true); }

msptiResult HcclReporter::RecordHcclMarker(const msptiActivityMarker* markActivity)
{
    if (markActivity == nullptr)
    {
        MSPTI_LOGE("markActivity is nullptr, record fail");
        return MSPTI_ERROR_INNER;
    }

    {
        std::lock_guard<std::mutex> lock(markMutex_);
        // 如果markId2HcclOp_中没有这个算子, 认为是新增的, 需要补充start,
        if (markActivity->flag == MSPTI_ACTIVITY_FLAG_MARKER_START_WITH_DEVICE)
        {
            return RecordStartMarker(markActivity);
        }

        if (markActivity->flag == MSPTI_ACTIVITY_FLAG_MARKER_END_WITH_DEVICE)
        {
            return ReportHcclData(markActivity);
        }
    }
    MSPTI_LOGE("mark isn't target kind, markId: %lu, kind: %d", markActivity->id, markActivity->kind);
    return MSPTI_ERROR_INNER;
}

msptiResult HcclReporter::RecordHcclOp(uint32_t markId, std::shared_ptr<HcclOpDesc> opDesc)
{
    std::lock_guard<std::mutex> lock(markMutex_);
    markId2HcclOp_[markId] = std::move(opDesc);
    return MSPTI_SUCCESS;
}

msptiResult HcclReporter::ReportHcclActivity(std::shared_ptr<HcclOpDesc> hcclOpDesc)
{
    msptiActivityHccl activityHccl{};
    activityHccl.kind = MSPTI_ACTIVITY_KIND_HCCL;
    activityHccl.name = GetSharedHcclName(hcclOpDesc->opName);
    activityHccl.ds.streamId = hcclOpDesc->streamId;
    activityHccl.ds.deviceId = hcclOpDesc->deviceId;
    activityHccl.bandWidth = hcclOpDesc->bandWidth;
    activityHccl.start = hcclOpDesc->start;
    activityHccl.end = hcclOpDesc->end;
    activityHccl.commName = GetSharedHcclName(hcclOpDesc->commName);
    if (Activity::ActivityManager::GetInstance()->Record(Common::ReinterpretConvert<msptiActivity*>(&activityHccl),
                                                         sizeof(msptiActivityHccl)) != MSPTI_SUCCESS)
    {
        MSPTI_LOGE_EVERY_N(Common::LOG_EVERY_N_FAILURE, "ReportHcclActivity fail, please check buffer");
        return MSPTI_ERROR_INNER;
    }
    return MSPTI_SUCCESS;
}

msptiResult HcclReporter::RecordStartMarker(const msptiActivityMarker* markActivity)
{
    auto it = markId2HcclOp_.find(markActivity->id);
    if (it == markId2HcclOp_.end())
    {
        MSPTI_LOGW_EVERY_N_TOTAL(Common::LOG_EVERY_N_FAILURE, startMarkMissCount_,
                                 "Start mark not cached, id: %" PRIu64 ", total: %" PRIu64, markActivity->id);
        return MSPTI_ERROR_INNER;
    }
    it->second->start = markActivity->timestamp;
    it->second->deviceId = markActivity->objectId.ds.deviceId;
    it->second->streamId = markActivity->objectId.ds.streamId;
    return MSPTI_SUCCESS;
}

msptiResult HcclReporter::ReportHcclData(const msptiActivityMarker* markActivity)
{
    auto it = markId2HcclOp_.find(markActivity->id);
    if (it == markId2HcclOp_.end())
    {
        MSPTI_LOGW_EVERY_N_TOTAL(Common::LOG_EVERY_N_FAILURE, endMarkMissCount_,
                                 "End mark not cached, id: %" PRIu64 ", total: %" PRIu64, markActivity->id);
        return MSPTI_ERROR_INNER;
    }
    it->second->end = markActivity->timestamp;
    // Drop the activity if the START marker never matched (start still 0).
    if (it->second->start == 0)
    {
        MSPTI_LOGW_EVERY_N_TOTAL(Common::LOG_EVERY_N_FAILURE, startMarkMissCount_,
                                 "Hccl start mark missed, drop activity, id: %" PRIu64 ", total: %" PRIu64,
                                 markActivity->id);
        markId2HcclOp_.erase(it);
        return MSPTI_ERROR_INNER;
    }
    HcclCalculator::CalculateBandWidth(it->second.get());
    ReportHcclActivity(it->second);
    markId2HcclOp_.erase(it);
    return MSPTI_SUCCESS;
}

const char* HcclReporter::GetSharedHcclName(const std::string& hcclName)
{
    std::lock_guard<std::mutex> lock(nameMutex_);
    if (!commNameCache_.count(hcclName))
    {
        commNameCache_[hcclName] = hcclName;
    }
    return commNameCache_[hcclName].c_str();
}
}  // namespace Parser
}  // namespace Mspti
