/* -------------------------------------------------------------------------
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This file is part of the MindStudio project.
 *
 * MindStudio is licensed under Mulan PSL v2.
 * You can use this software according to the terms and conditions of the Mulan PSL v2.
 * You may obtain a copy of Mulan PSL v2 at:
 *
 *    http://license.coscl.org.cn/MulanPSL2
 *
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
 * EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
 * MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
 * See the Mulan PSL v2 for more details.
 * -------------------------------------------------------------------------
 */

#ifndef MSPTI_PARSER_MSTX_PARSER_H
#define MSPTI_PARSER_MSTX_PARSER_H

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>

#include "csrc/activity/ascend/channel/channel_data.h"
#include "csrc/common/context_manager.h"
#include "csrc/common/inject/acl_inject.h"

namespace Mspti
{
namespace Parser
{
struct RangeStartContext
{
    AclrtStream stream;
    Common::DevTimeInfo devTimeInfo;
};

class MstxParser
{
   public:
    static MstxParser *GetInstance();

    msptiResult ReportMark(const char *msg, AclrtStream stream, const char *domain);

    msptiResult ReportRangeStartA(const char *msg, AclrtStream stream, uint64_t &markId, const char *domain);

    msptiResult ReportRangeEnd(uint64_t rangeId);

    void ReportMarkDataToActivity(uint32_t deviceId, const StepTraceBasic *stepTrace);

    bool IsInnerMarker(uint64_t markId);

    // Allocate and register an inner mark id without tracing the device.
    uint64_t AllocInnerMarkId(AclrtStream stream);

    // Emit the device START trace; unregister the id on failure.
    msptiResult StartInnerDeviceTrace(AclrtStream stream, uint64_t markId);

    msptiResult InnerDeviceEndA(uint64_t rangeId);

   private:
    MstxParser() = default;
    ~MstxParser();
    explicit MstxParser(const MstxParser &obj) = delete;
    MstxParser &operator=(const MstxParser &obj) = delete;
    explicit MstxParser(MstxParser &&obj) = delete;
    MstxParser &operator=(MstxParser &&obj) = delete;
    const std::string *TryCacheMarkMsg(const char *msg);

   private:
    // Marker
    std::atomic<uint64_t> gMarkId_{0};
    static constexpr uint32_t MARK_TAG_ID{11};
    std::mutex rangeInfoMtx_;

    std::mutex deviceRangeInfoMtx_;
    std::unordered_map<uint64_t, Common::DevTimeInfo> deviceMarkId2Context_;
    std::unordered_map<uint64_t, RangeStartContext> markId2Context_;
    static std::unordered_map<std::uint64_t, std::string> hashMarkMsg_;
    static std::mutex markMsgMtx_;

    // Inner Marker
    static std::mutex innerMarkerMutex_;
    static std::unordered_map<uint64_t, AclrtStream> innerMarkIds;
};
}  // namespace Parser
}  // namespace Mspti
#endif  // MSPTI_PARSER_MSTX_PARSER_H
