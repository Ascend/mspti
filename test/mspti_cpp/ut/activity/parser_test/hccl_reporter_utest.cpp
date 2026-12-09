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
#include "csrc/activity/ascend/entity/hccl_op_desc.h"
#include "csrc/activity/ascend/parser/hccl_reporter.h"
#include "csrc/common/inject/hccl_inject.h"
#include "csrc/common/utils.h"
#include "gtest/gtest.h"
#include "mockcpp/mockcpp.hpp"
#include "securec.h"

namespace
{
class HcclReporterUtest : public testing::Test
{
   protected:
    virtual void SetUp() { GlobalMockObject::verify(); }
    virtual void TearDown() {}
};

TEST_F(HcclReporterUtest, ShouldRetSuccessWhenRecordUnknownMarker)
{
    uint64_t startTime = 100;
    uint64_t endTime = 200;
    uint64_t markId = 1;
    auto instance = Mspti::Parser::HcclReporter::GetInstance();
    EXPECT_EQ(MSPTI_ERROR_INNER, instance->RecordHcclMarker(nullptr));
    msptiActivityMarker* startMarkActivity = new msptiActivityMarker();
    startMarkActivity->timestamp = startTime;
    startMarkActivity->objectId.ds.deviceId = 1;
    startMarkActivity->objectId.ds.streamId = 1;
    startMarkActivity->flag = MSPTI_ACTIVITY_FLAG_MARKER_START_WITH_DEVICE;
    startMarkActivity->id = 1;

    msptiActivityMarker* endMarkActivity = new msptiActivityMarker();
    endMarkActivity->timestamp = endTime;
    endMarkActivity->objectId.ds.deviceId = 1;
    endMarkActivity->objectId.ds.streamId = 1;
    endMarkActivity->flag = MSPTI_ACTIVITY_FLAG_MARKER_END_WITH_DEVICE;
    endMarkActivity->id = 1;

    EXPECT_EQ(MSPTI_ERROR_INNER, instance->RecordHcclMarker(startMarkActivity));
    EXPECT_EQ(MSPTI_ERROR_INNER, instance->RecordHcclMarker(endMarkActivity));
}

TEST_F(HcclReporterUtest, ShouldRetSuccessWhenRecordHcclMarker)
{
    uint64_t startTime = 100;
    uint64_t endTime = 200;
    auto instance = Mspti::Parser::HcclReporter::GetInstance();
    EXPECT_EQ(MSPTI_ERROR_INNER, instance->RecordHcclMarker(nullptr));
    uint64_t markId = 1;
    std::shared_ptr<HcclOpDesc> hcclOpDesc = std::make_shared<HcclOpDesc>();
    hcclOpDesc->opName = "hcclAllReduce";
    hcclOpDesc->streamId = 1;
    hcclOpDesc->deviceId = 1;
    EXPECT_EQ(MSPTI_SUCCESS, instance->RecordHcclOp(markId, hcclOpDesc));

    msptiActivityMarker* startMarkActivity = new msptiActivityMarker();
    startMarkActivity->timestamp = startTime;
    startMarkActivity->objectId.ds.deviceId = 1;
    startMarkActivity->objectId.ds.streamId = 1;
    startMarkActivity->flag = MSPTI_ACTIVITY_FLAG_MARKER_START_WITH_DEVICE;
    startMarkActivity->id = 1;

    msptiActivityMarker* endMarkActivity = new msptiActivityMarker();
    endMarkActivity->timestamp = endTime;
    endMarkActivity->objectId.ds.deviceId = 1;
    endMarkActivity->objectId.ds.streamId = 1;
    endMarkActivity->flag = MSPTI_ACTIVITY_FLAG_MARKER_END_WITH_DEVICE;
    endMarkActivity->id = 1;

    EXPECT_EQ(MSPTI_SUCCESS, instance->RecordHcclMarker(startMarkActivity));
    EXPECT_EQ(MSPTI_SUCCESS, instance->RecordHcclMarker(endMarkActivity));
}

TEST_F(HcclReporterUtest, ShouldRetSuccessWhenRecordHcclOp)
{
    uint64_t markId = 1;
    uint64_t startTime = 100;
    uint64_t endTime = 200;
    auto instance = Mspti::Parser::HcclReporter::GetInstance();
    std::shared_ptr<HcclOpDesc> hcclOpDesc = std::make_shared<HcclOpDesc>();
    hcclOpDesc->opName = "hcclAllReduce";
    hcclOpDesc->streamId = 1;
    hcclOpDesc->deviceId = 1;
    hcclOpDesc->bandWidth = 0.1f;
    hcclOpDesc->start = startTime;
    hcclOpDesc->end = endTime;
    EXPECT_EQ(MSPTI_SUCCESS, instance->RecordHcclOp(markId, hcclOpDesc));
}

TEST_F(HcclReporterUtest, ShouldDropActivityWhenEndMarkerArrivesWithoutStart)
{
    uint32_t markId = 42;
    uint64_t endTime = 200;
    auto instance = Mspti::Parser::HcclReporter::GetInstance();
    std::shared_ptr<HcclOpDesc> hcclOpDesc = std::make_shared<HcclOpDesc>();
    hcclOpDesc->opName = "HcclAllReduce";
    EXPECT_EQ(MSPTI_SUCCESS, instance->RecordHcclOp(markId, hcclOpDesc));

    msptiActivityMarker endMarkActivity{};
    endMarkActivity.timestamp = endTime;
    endMarkActivity.objectId.ds.deviceId = 1;
    endMarkActivity.objectId.ds.streamId = 1;
    endMarkActivity.flag = MSPTI_ACTIVITY_FLAG_MARKER_END_WITH_DEVICE;
    endMarkActivity.id = markId;
    // START marker missing: the activity must be dropped instead of reported.
    EXPECT_EQ(MSPTI_ERROR_INNER, instance->RecordHcclMarker(&endMarkActivity));
}

TEST_F(HcclReporterUtest, ShouldRetSuccessWhenReportHcclActivity)
{
    uint64_t startTime = 100;
    uint64_t endTime = 200;
    auto instance = Mspti::Parser::HcclReporter::GetInstance();
    std::shared_ptr<HcclOpDesc> hcclOpDesc = std::make_shared<HcclOpDesc>();
    hcclOpDesc->opName = "hcclAllReduce";
    hcclOpDesc->streamId = 1;
    hcclOpDesc->deviceId = 1;
    hcclOpDesc->bandWidth = 0.1f;
    hcclOpDesc->start = startTime;
    hcclOpDesc->end = endTime;
    EXPECT_EQ(MSPTI_SUCCESS, instance->ReportHcclActivity(hcclOpDesc));
}
}  // namespace
