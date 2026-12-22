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
#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "csrc/activity/activity_manager.h"
#include "csrc/activity/ascend/dev_task_manager.h"
#include "csrc/activity/ascend/parser/kernel_parser.h"
#include "csrc/activity/ascend/parser/parser_manager.h"
#include "csrc/activity/ascend/reporter/external_correlation_reporter.h"
#include "csrc/common/context_manager.h"
#include "csrc/common/runtime_utils.h"
#include "csrc/common/utils.h"
#include "gtest/gtest.h"
#include "ld_preload_test_helper.h"
#include "mockcpp/mockcpp.hpp"
#include "mspti.h"
#include "securec.h"

namespace
{
std::atomic<uint64_t> g_records{0};

std::atomic<uint64_t> g_massive_records{0};
std::atomic<uint64_t> g_total_records{0};
int g_nullBufferRecords = 0;

class ActivityUtest : public testing::Test
{
   protected:
    virtual void SetUp() { GlobalMockObject::verify(); }
    virtual void TearDown() {}
};

void UserBufferRequest(uint8_t **buffer, size_t *size, size_t *maxNumRecords)
{
    printf("========== UserBufferRequest ============\n");
    constexpr uint32_t bufSize = 2 * 1024 * 1024;
    *buffer = static_cast<uint8_t *>(malloc(bufSize));
    *size = bufSize;
    *maxNumRecords = 0;
}

void UserLittleBufferRequest(uint8_t **buffer, size_t *size, size_t *maxNumRecords)
{
    printf("========== UserBufferRequest ============\n");
    constexpr uint32_t bufSize = 1024;
    *buffer = static_cast<uint8_t *>(malloc(bufSize));
    *size = bufSize;
    *maxNumRecords = 0;
}

uint8_t g_smallActivityBuffer[64];

void SmallActivityBufferRequest(uint8_t **buffer, size_t *size, size_t *maxNumRecords)
{
    *buffer = g_smallActivityBuffer;
    *size = sizeof(g_smallActivityBuffer);
    *maxNumRecords = 0;
}

void UserNullBufferRequest(uint8_t **buffer, size_t *size, size_t *maxNumRecords)
{
    printf("========== UserBufferRequest ============\n");
    static int callCount = 0;
    if (callCount < 1)
    {
        *buffer = nullptr;
        *size = 0;
        *maxNumRecords = 0;
    }
    else
    {
        constexpr uint32_t bufSize = 2 * 1024 * 1024;
        *buffer = static_cast<uint8_t *>(malloc(bufSize));
        *size = bufSize;
        *maxNumRecords = 0;
    }
    callCount++;
}

void UserNullBufferComplete(uint8_t *buffer, size_t size, size_t validSize)
{
    printf("========== UserBufferComplete ============\n");
    if (validSize > 0)
    {
        msptiActivity *pRecord = NULL;
        msptiResult status = MSPTI_SUCCESS;
        do
        {
            status = msptiActivityGetNextRecord(buffer, validSize, &pRecord);
            if (status == MSPTI_SUCCESS)
            {
                g_nullBufferRecords++;
            }
            else if (status == MSPTI_ERROR_MAX_LIMIT_REACHED)
            {
                break;
            }
        } while (true);
    }
    free(buffer);
}

static void ActivityParser(msptiActivity *pRecord)
{
    g_records++;
    if (pRecord->kind == MSPTI_ACTIVITY_KIND_MARKER)
    {
        msptiActivityMarker *activity = reinterpret_cast<msptiActivityMarker *>(pRecord);
        if (activity->sourceKind == MSPTI_ACTIVITY_SOURCE_KIND_HOST)
        {
            printf("kind: %d, mode: %d, timestamp: %lu, markId: %lu, processId: %d, threadId: %u, name: %s\n",
                   activity->kind, activity->sourceKind, activity->timestamp, activity->id,
                   activity->objectId.pt.processId, activity->objectId.pt.threadId, activity->name);
        }
    }
}

void MassiveBufferComplete(uint8_t *buffer, size_t size, size_t validSize)
{
    if (validSize > 0)
    {
        msptiActivity *pRecord = NULL;
        msptiResult status = MSPTI_SUCCESS;
        do
        {
            status = msptiActivityGetNextRecord(buffer, validSize, &pRecord);
            if (status == MSPTI_SUCCESS)
            {
                g_massive_records++;
            }
            else if (status == MSPTI_ERROR_MAX_LIMIT_REACHED)
            {
                break;
            }
        } while (true);
    }
    free(buffer);
}

void UserBufferComplete(uint8_t *buffer, size_t size, size_t validSize)
{
    printf("========== UserBufferComplete ============\n");
    if (validSize > 0)
    {
        msptiActivity *pRecord = NULL;
        msptiResult status = MSPTI_SUCCESS;
        do
        {
            status = msptiActivityGetNextRecord(buffer, validSize, &pRecord);
            if (status == MSPTI_SUCCESS)
            {
                ActivityParser(pRecord);
            }
            else if (status == MSPTI_ERROR_MAX_LIMIT_REACHED)
            {
                break;
            }
        } while (true);
    }
    free(buffer);
}

void TestActivityApi()
{
    constexpr uint64_t timeStamp = 1614659207688700;
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_API));
    msptiActivityApi api;
    api.kind = MSPTI_ACTIVITY_KIND_API;
    api.start = timeStamp;
    api.end = timeStamp;
    api.pt.processId = 0;
    api.pt.threadId = 0;
    api.correlationId = 1;
    api.name = "Api";
    Mspti::Activity::ActivityManager::GetInstance()->Record(reinterpret_cast<msptiActivity *>(&api), sizeof(api));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_API));
}

void TestActivityKernel()
{
    constexpr uint64_t timeStamp = 1614659207688700;
    constexpr uint32_t streamId = 3;
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_KERNEL));
    msptiActivityKernel kernel;
    kernel.kind = MSPTI_ACTIVITY_KIND_KERNEL;
    kernel.start = timeStamp;
    kernel.end = timeStamp;
    kernel.ds.deviceId = 0;
    kernel.ds.streamId = streamId;
    kernel.correlationId = 1;
    kernel.type = "KERNEL_AIVEC";
    kernel.name = "Kernel";
    Mspti::Activity::ActivityManager::GetInstance()->Record(reinterpret_cast<msptiActivity *>(&kernel), sizeof(kernel));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_KERNEL));
}

void RecordMassiveMarkerActivity()
{
    msptiActivityMarker activity;
    constexpr uint64_t timeStamp = 1614659207688700;
    constexpr uint32_t markNum = 10000;
    constexpr uint32_t flushPeriod = 20;
    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    for (size_t i = 0; i < markNum; ++i)
    {
        activity.kind = MSPTI_ACTIVITY_KIND_MARKER;
        activity.sourceKind = MSPTI_ACTIVITY_SOURCE_KIND_HOST;
        activity.timestamp = timeStamp;
        activity.id = i;
        activity.objectId.pt.processId = 0;
        activity.objectId.pt.threadId = 0;
        activity.name = "UserMark";
        instance->Record(reinterpret_cast<msptiActivity *>(&activity), sizeof(activity));
        g_total_records += 1;
        if (i % flushPeriod == 0)
        {
            EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
        }
    }
}

TEST_F(ActivityUtest, ShouldRetSuccessWhenSetAllKindWithCorrectApiInvocationSequence)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, UserBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(0));
    msptiActivityMarker activity;
    constexpr uint64_t timeStamp = 1614659207688700;
    constexpr uint32_t markNum = 10;
    uint64_t totalActivitys = 0;
    for (size_t i = 0; i < markNum; ++i)
    {
        activity.kind = MSPTI_ACTIVITY_KIND_MARKER;
        activity.sourceKind = MSPTI_ACTIVITY_SOURCE_KIND_HOST;
        activity.timestamp = timeStamp;
        activity.id = i;
        activity.objectId.pt.processId = 0;
        activity.objectId.pt.threadId = 0;
        activity.name = "UserMark";
        instance->Record(reinterpret_cast<msptiActivity *>(&activity), sizeof(activity));
        totalActivitys += 1;
    }
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    TestActivityApi();
    totalActivitys += 1;
    TestActivityKernel();
    totalActivitys += 1;
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    EXPECT_EQ(totalActivitys, g_records.load());
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetAllDevice());
}

TEST_F(ActivityUtest, ShouldRetInvalidParameterErrorWhenSetWrongParam)
{
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityRegisterCallbacks(nullptr, nullptr));
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityEnable(MSPTI_ACTIVITY_KIND_FORCE_INT));
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityDisable(MSPTI_ACTIVITY_KIND_FORCE_INT));
    msptiActivity *activity;
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityGetNextRecord(nullptr, 0, &activity));
}

TEST_F(ActivityUtest, IsActivityKindEnableWillReturnTrueWhenEnableMarkerKind)
{
    msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER);
    EXPECT_EQ(true, Mspti::Activity::ActivityManager::GetInstance()->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));
    msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER);
}

TEST_F(ActivityUtest, IsActivityKindEnableWillReturnFalseWhenNotEnableMarkerKind)
{
    msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER);
    EXPECT_EQ(false, Mspti::Activity::ActivityManager::GetInstance()->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));
}

TEST_F(ActivityUtest, MsptiActivityIsEnabledWillReturnTrueWhenEnableMarkerKind)
{
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(true, msptiActivityIsEnabled(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
}

TEST_F(ActivityUtest, MsptiActivityIsEnabledWillReturnFalseWhenDisableMarkerKind)
{
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(false, msptiActivityIsEnabled(MSPTI_ACTIVITY_KIND_MARKER));
}

TEST_F(ActivityUtest, ActivityKindQueriesWillReturnFalseWhenKindIsOutOfRange)
{
    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    const msptiActivityKind invalidKinds[] = {
        static_cast<msptiActivityKind>(-1),  MSPTI_ACTIVITY_KIND_INVALID,   MSPTI_ACTIVITY_KIND_COUNT,
        static_cast<msptiActivityKind>(100), MSPTI_ACTIVITY_KIND_FORCE_INT,
    };

    for (auto kind : invalidKinds)
    {
        EXPECT_FALSE(instance->IsActivityKindEnable(kind));
        EXPECT_FALSE(instance->IsHostReportAllowed(kind));
        EXPECT_FALSE(msptiActivityIsEnabled(kind));
    }
}

TEST_F(ActivityUtest, ShouldRetSuccessWhenSetPeriodFlushTime)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserLittleBufferRequest, UserBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(0));

    msptiActivityMarker activity;
    constexpr uint64_t timeStamp = 1614659207688700;
    constexpr uint32_t markNum = 10;
    constexpr uint32_t testPeriodFlushTime = 1;
    constexpr uint32_t sleepTime = 100000;
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushPeriod(testPeriodFlushTime));
    for (size_t i = 0; i < markNum; ++i)
    {
        usleep(sleepTime);
        activity.kind = MSPTI_ACTIVITY_KIND_MARKER;
        activity.sourceKind = MSPTI_ACTIVITY_SOURCE_KIND_HOST;
        activity.timestamp = timeStamp;
        activity.id = i;
        activity.objectId.pt.processId = 0;
        activity.objectId.pt.threadId = 0;
        activity.name = "UserMark";
        instance->Record(reinterpret_cast<msptiActivity *>(&activity), sizeof(activity));
    }
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushPeriod(0));
    for (size_t i = 0; i < markNum; ++i)
    {
        usleep(sleepTime);
        activity.kind = MSPTI_ACTIVITY_KIND_MARKER;
        activity.sourceKind = MSPTI_ACTIVITY_SOURCE_KIND_HOST;
        activity.timestamp = timeStamp;
        activity.id = i + markNum;
        activity.objectId.pt.processId = 0;
        activity.objectId.pt.threadId = 0;
        activity.name = "UserMark";
        instance->Record(reinterpret_cast<msptiActivity *>(&activity), sizeof(activity));
    }
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetAllDevice());
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
}

TEST_F(ActivityUtest, ShouldRetSuccessWhenPushAndPopExternalCorrelationId)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, UserBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_EXTERNAL_CORRELATION));
    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(0));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityPushExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, 0));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityPushExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, 1));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityPushExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_UNKNOWN, 1));

    EXPECT_EQ(MSPTI_SUCCESS, Mspti::Reporter::ExternalCorrelationReporter::GetInstance()->ReportExternalCorrelationId(
                                 1, Mspti::Common::Utils::GetTid()));

    uint64_t value = 12345678901234567890;  // 一个具体的uint64_t类型的变量
    uint64_t *test = &value;
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityPopExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, test));
    EXPECT_EQ(1, *test);

    EXPECT_EQ(MSPTI_SUCCESS, Mspti::Reporter::ExternalCorrelationReporter::GetInstance()->ReportExternalCorrelationId(
                                 1, Mspti::Common::Utils::GetTid()));

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityPopExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_UNKNOWN, test));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityPopExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, test));
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetAllDevice());
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_EXTERNAL_CORRELATION));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
}

TEST_F(ActivityUtest, ExternalCorrelationPushPopIsolatedAcrossThreads)
{
    std::promise<void> aReady;
    std::promise<void> bReady;
    std::promise<void> aPopped;
    auto aReadyFuture = aReady.get_future();
    auto bReadyFuture = bReady.get_future();
    auto aPoppedFuture = aPopped.get_future();
    uint64_t aId = 0;
    uint64_t bId = 0;
    msptiResult aPush = MSPTI_ERROR_INNER;
    msptiResult bPush = MSPTI_ERROR_INNER;
    msptiResult aPop = MSPTI_ERROR_INNER;
    msptiResult bPop = MSPTI_ERROR_INNER;

    std::thread a(
        [&]()
        {
            aPush = msptiActivityPushExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, 111);
            aReady.set_value();
            bReadyFuture.wait();
            aPop = msptiActivityPopExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, &aId);
            aPopped.set_value();
        });
    std::thread b(
        [&]()
        {
            aReadyFuture.wait();
            bPush = msptiActivityPushExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, 222);
            bReady.set_value();
            aPoppedFuture.wait();
            bPop = msptiActivityPopExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, &bId);
        });
    a.join();
    b.join();
    EXPECT_EQ(MSPTI_SUCCESS, aPush);
    EXPECT_EQ(MSPTI_SUCCESS, bPush);
    EXPECT_EQ(MSPTI_SUCCESS, aPop);
    EXPECT_EQ(MSPTI_SUCCESS, bPop);
    EXPECT_EQ(111ULL, aId);
    EXPECT_EQ(222ULL, bId);
}

std::mutex g_externalRecordsMutex;
std::vector<msptiActivityExternalCorrelation> g_externalRecords;

msptiResult CaptureExternalCorrelationRecord(Mspti::Activity::ActivityManager * /*self*/, msptiActivity *activity,
                                             size_t size)
{
    if (activity != nullptr && activity->kind == MSPTI_ACTIVITY_KIND_EXTERNAL_CORRELATION &&
        size == sizeof(msptiActivityExternalCorrelation))
    {
        std::lock_guard<std::mutex> lock(g_externalRecordsMutex);
        g_externalRecords.push_back(*reinterpret_cast<msptiActivityExternalCorrelation *>(activity));
    }
    return MSPTI_SUCCESS;
}

TEST_F(ActivityUtest, ExternalCorrelationRecordsUseSourceThread)
{
    // The reporting callback is intentionally invoked from the main thread,
    // while both source threads remain inside independent external scopes.
    MOCKER_CPP(&Mspti::Activity::ActivityManager::IsActivityKindEnable).stubs().will(returnValue(true));
    MOCKER_CPP(&Mspti::Activity::ActivityManager::Record).stubs().will(invoke(CaptureExternalCorrelationRecord));
    {
        std::lock_guard<std::mutex> lock(g_externalRecordsMutex);
        g_externalRecords.clear();
    }

    std::promise<uint32_t> aTidPromise;
    std::promise<uint32_t> bTidPromise;
    auto aTid = aTidPromise.get_future();
    auto bTid = bTidPromise.get_future();
    std::promise<void> release;
    auto releaseFuture = release.get_future().share();
    uint64_t aPoppedId = 0;
    uint64_t bPoppedId = 0;
    msptiResult aPushRc = MSPTI_ERROR_INNER;
    msptiResult bPushRc = MSPTI_ERROR_INNER;
    msptiResult aPopRc = MSPTI_ERROR_INNER;
    msptiResult bPopRc = MSPTI_ERROR_INNER;

    std::thread a(
        [&]()
        {
            aPushRc = msptiActivityPushExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, 111);
            aTidPromise.set_value(Mspti::Common::Utils::GetTid());
            releaseFuture.wait();
            aPopRc = msptiActivityPopExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, &aPoppedId);
        });
    std::thread b(
        [&]()
        {
            bPushRc = msptiActivityPushExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, 222);
            bTidPromise.set_value(Mspti::Common::Utils::GetTid());
            releaseFuture.wait();
            bPopRc = msptiActivityPopExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, &bPoppedId);
        });

    uint32_t threadA = aTid.get();
    uint32_t threadB = bTid.get();
    auto *context = Mspti::Common::ContextManager::GetInstance();
    auto correlationA = context->UpdateAndReportCorrelationId(threadA);
    auto correlationB = context->UpdateAndReportCorrelationId(threadB);
    release.set_value();
    a.join();
    b.join();

    EXPECT_EQ(MSPTI_SUCCESS, aPushRc);
    EXPECT_EQ(MSPTI_SUCCESS, bPushRc);
    EXPECT_EQ(MSPTI_SUCCESS, aPopRc);
    EXPECT_EQ(MSPTI_SUCCESS, bPopRc);
    EXPECT_NE(threadA, threadB);
    EXPECT_EQ(111ULL, aPoppedId);
    EXPECT_EQ(222ULL, bPoppedId);
    std::lock_guard<std::mutex> lock(g_externalRecordsMutex);
    ASSERT_EQ(2U, g_externalRecords.size());
    EXPECT_EQ(correlationA, g_externalRecords[0].correlationId);
    EXPECT_EQ(111ULL, g_externalRecords[0].externalId);
    EXPECT_EQ(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, g_externalRecords[0].externalKind);
    EXPECT_EQ(correlationB, g_externalRecords[1].correlationId);
    EXPECT_EQ(222ULL, g_externalRecords[1].externalId);
    EXPECT_EQ(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, g_externalRecords[1].externalKind);
}

TEST_F(ActivityUtest, ExternalCorrelationStateExpiresWhenThreadExitsWithoutPop)
{
    MOCKER_CPP(&Mspti::Activity::ActivityManager::IsActivityKindEnable).stubs().will(returnValue(true));
    MOCKER_CPP(&Mspti::Activity::ActivityManager::Record).stubs().will(invoke(CaptureExternalCorrelationRecord));
    {
        std::lock_guard<std::mutex> lock(g_externalRecordsMutex);
        g_externalRecords.clear();
    }
    uint32_t threadId = 0;
    msptiResult pushRc = MSPTI_ERROR_INNER;
    std::thread worker(
        [&]()
        {
            pushRc = msptiActivityPushExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, 333);
            threadId = Mspti::Common::Utils::GetTid();
            // Deliberately exit without Pop: the reporter must not retain this scope.
        });
    worker.join();
    ASSERT_EQ(MSPTI_SUCCESS, pushRc);

    EXPECT_EQ(MSPTI_SUCCESS,
              Mspti::Reporter::ExternalCorrelationReporter::GetInstance()->ReportExternalCorrelationId(919, threadId));
    std::lock_guard<std::mutex> lock(g_externalRecordsMutex);
    EXPECT_TRUE(g_externalRecords.empty());
}

TEST_F(ActivityUtest, ExternalCorrelationRepeatedPushPopAcrossThreads)
{
    constexpr uint32_t kThreads = 8;
    constexpr uint32_t kIterations = 1000;
    std::atomic<uint32_t> failures{0};
    std::vector<std::thread> workers;
    auto start = std::chrono::steady_clock::now();
    for (uint32_t thread = 0; thread < kThreads; ++thread)
    {
        workers.emplace_back(
            [&, thread]()
            {
                for (uint32_t i = 0; i < kIterations; ++i)
                {
                    uint64_t expected = static_cast<uint64_t>(thread) * kIterations + i + 1;
                    auto pushRc =
                        msptiActivityPushExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, expected);
                    uint64_t popped = 0;
                    auto popRc =
                        msptiActivityPopExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, &popped);
                    if (pushRc != MSPTI_SUCCESS || popRc != MSPTI_SUCCESS || popped != expected)
                    {
                        ++failures;
                    }
                }
            });
    }
    for (auto &worker : workers)
    {
        worker.join();
    }
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    // Report elapsed time for comparison; do not enforce a flaky CI timing threshold.
    printf("External correlation: %u threads x %u Push/Pop pairs: %lld ms\n", kThreads, kIterations,
           static_cast<long long>(elapsed.count()));
    EXPECT_EQ(0U, failures.load());
}

// Hold a report in ActivityManager::Record while the source thread exits.
// A shared_ptr held by that report must not keep the source TID registered.
struct BlockingExternalRecordState
{
    std::promise<void> entered;
    std::shared_future<void> release;
};

BlockingExternalRecordState *g_blockingExternalRecordState = nullptr;

msptiResult CaptureBlockedExternalCorrelationRecord(Mspti::Activity::ActivityManager *self, msptiActivity *activity,
                                                    size_t size)
{
    if (activity != nullptr && activity->kind == MSPTI_ACTIVITY_KIND_EXTERNAL_CORRELATION &&
        size == sizeof(msptiActivityExternalCorrelation))
    {
        auto *record = reinterpret_cast<msptiActivityExternalCorrelation *>(activity);
        if (record->correlationId == 9001ULL)
        {
            g_blockingExternalRecordState->entered.set_value();
            g_blockingExternalRecordState->release.wait();
        }
    }
    return CaptureExternalCorrelationRecord(self, activity, size);
}

TEST_F(ActivityUtest, ExternalCorrelationDoesNotReuseExitedThreadScopeDuringInFlightReport)
{
    MOCKER_CPP(&Mspti::Activity::ActivityManager::IsActivityKindEnable).stubs().will(returnValue(true));
    MOCKER_CPP(&Mspti::Activity::ActivityManager::Record).stubs().will(invoke(CaptureBlockedExternalCorrelationRecord));
    {
        std::lock_guard<std::mutex> lock(g_externalRecordsMutex);
        g_externalRecords.clear();
    }

    std::promise<void> releaseWorker;
    auto releaseWorkerFuture = releaseWorker.get_future();
    std::promise<uint32_t> sourceTidPromise;
    auto sourceTidFuture = sourceTidPromise.get_future();
    msptiResult pushRc = MSPTI_ERROR_INNER;
    std::thread source(
        [&]()
        {
            pushRc = msptiActivityPushExternalCorrelationId(MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, 111);
            sourceTidPromise.set_value(Mspti::Common::Utils::GetTid());
            releaseWorkerFuture.wait();
            // Exit without Pop, while a report still owns this ThreadStacks.
        });
    uint32_t sourceTid = sourceTidFuture.get();

    std::promise<void> releaseRecord;
    BlockingExternalRecordState blockedState;
    blockedState.release = releaseRecord.get_future().share();
    auto recordEntered = blockedState.entered.get_future();
    g_blockingExternalRecordState = &blockedState;

    msptiResult firstReportRc = MSPTI_ERROR_INNER;
    std::thread reporter(
        [&]()
        {
            firstReportRc = Mspti::Reporter::ExternalCorrelationReporter::GetInstance()->ReportExternalCorrelationId(
                9001, sourceTid);
        });
    auto enteredStatus = recordEntered.wait_for(std::chrono::seconds(5));

    releaseWorker.set_value();
    source.join();  // TLS destructor must unregister sourceTid, even with reporter blocked.

    // Simulate a later CANN event carrying the reused source TID. The new
    // thread did not Push any scope, so it must not inherit externalId=111.
    auto reusedTidReportRc =
        Mspti::Reporter::ExternalCorrelationReporter::GetInstance()->ReportExternalCorrelationId(9002, sourceTid);

    releaseRecord.set_value();
    reporter.join();
    g_blockingExternalRecordState = nullptr;

    EXPECT_EQ(MSPTI_SUCCESS, pushRc);
    EXPECT_EQ(std::future_status::ready, enteredStatus);
    EXPECT_EQ(MSPTI_SUCCESS, firstReportRc);
    EXPECT_EQ(MSPTI_SUCCESS, reusedTidReportRc);
    std::lock_guard<std::mutex> lock(g_externalRecordsMutex);
    ASSERT_EQ(1U, g_externalRecords.size());
    EXPECT_EQ(9001ULL, g_externalRecords[0].correlationId);
    EXPECT_EQ(111ULL, g_externalRecords[0].externalId);
}

TEST_F(ActivityUtest, GetRecordSuccessWhenBufferNull)
{
    size_t validSize = sizeof(msptiActivityMarker);
    uint8_t *buffer = nullptr;
    msptiActivity *pRecord = NULL;
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityGetNextRecord(buffer, validSize, &pRecord));

    buffer = static_cast<uint8_t *>(malloc(validSize));
    msptiActivityMarker *activity = new msptiActivityMarker();
    activity->kind = MSPTI_ACTIVITY_KIND_MARKER;
    memcpy_s(buffer, validSize, activity, sizeof(msptiActivityMarker));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetNextRecord(buffer, validSize, &pRecord));

    validSize = 1;
    EXPECT_EQ(MSPTI_ERROR_MAX_LIMIT_REACHED, msptiActivityGetNextRecord(buffer, validSize, &pRecord));
    free(buffer);
}

// Fill `count` consecutive MARKER records in `buffer` with sequential ids.
void FillMarkerBuffer(uint8_t *buffer, size_t count, uint64_t firstId)
{
    for (size_t i = 0; i < count; i++)
    {
        msptiActivityMarker marker;
        (void)memset_s(&marker, sizeof(marker), 0, sizeof(marker));
        marker.kind = MSPTI_ACTIVITY_KIND_MARKER;
        marker.id = firstId + i;
        (void)memcpy_s(buffer + i * sizeof(msptiActivityMarker), sizeof(msptiActivityMarker), &marker,
                       sizeof(msptiActivityMarker));
    }
}

TEST_F(ActivityUtest, GetRecordReturnsInvalidParameterWhenRecordPointerNull)
{
    size_t validSize = sizeof(msptiActivityMarker);
    uint8_t *buffer = static_cast<uint8_t *>(malloc(validSize));
    FillMarkerBuffer(buffer, 1, 0);
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityGetNextRecord(buffer, validSize, nullptr));
    free(buffer);
}

TEST_F(ActivityUtest, GetRecordReturnsMaxLimitWhenValidSizeZero)
{
    size_t validSize = sizeof(msptiActivityMarker);
    uint8_t *buffer = static_cast<uint8_t *>(malloc(validSize));
    FillMarkerBuffer(buffer, 1, 0);
    msptiActivity *pRecord = nullptr;
    EXPECT_EQ(MSPTI_ERROR_MAX_LIMIT_REACHED, msptiActivityGetNextRecord(buffer, 0, &pRecord));
    EXPECT_EQ(nullptr, pRecord);
    free(buffer);
}

TEST_F(ActivityUtest, GetRecordReturnsInvalidParameterWhenPrevRecordOutOfBuffer)
{
    size_t validSize = sizeof(msptiActivityMarker);
    uint8_t *bufferA = static_cast<uint8_t *>(malloc(validSize));
    uint8_t *bufferB = static_cast<uint8_t *>(malloc(validSize));
    FillMarkerBuffer(bufferA, 1, 101);
    FillMarkerBuffer(bufferB, 1, 201);

    msptiActivity *pRecord = nullptr;
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetNextRecord(bufferA, validSize, &pRecord));
    EXPECT_EQ(101, reinterpret_cast<msptiActivityMarker *>(pRecord)->id);
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityGetNextRecord(bufferB, validSize, &pRecord));

    free(bufferA);
    free(bufferB);
}

TEST_F(ActivityUtest, GetRecordReturnsMaxLimitWhenPrevHeaderTruncated)
{
    size_t validSize = sizeof(msptiActivityMarker);
    uint8_t *buffer = static_cast<uint8_t *>(malloc(validSize));
    FillMarkerBuffer(buffer, 1, 0);
    msptiActivity *pRecord = reinterpret_cast<msptiActivity *>(buffer + validSize - 1);
    EXPECT_EQ(MSPTI_ERROR_MAX_LIMIT_REACHED, msptiActivityGetNextRecord(buffer, validSize, &pRecord));
    free(buffer);
}

TEST_F(ActivityUtest, GetRecordReturnsInvalidKindWhenPrevKindInvalid)
{
    size_t validSize = sizeof(msptiActivityMarker);
    uint8_t *buffer = static_cast<uint8_t *>(malloc(validSize));
    (void)memset_s(buffer, validSize, 0, validSize);
    msptiActivity *pRecord = reinterpret_cast<msptiActivity *>(buffer);
    EXPECT_EQ(MSPTI_ERROR_INVALID_KIND, msptiActivityGetNextRecord(buffer, validSize, &pRecord));
    free(buffer);
}

TEST_F(ActivityUtest, GetRecordReturnsInvalidKindWhenCurrentKindInvalid)
{
    size_t validSize = sizeof(msptiActivityMarker);
    uint8_t *buffer = static_cast<uint8_t *>(malloc(validSize));
    (void)memset_s(buffer, validSize, 0, validSize);
    msptiActivity *pRecord = nullptr;
    EXPECT_EQ(MSPTI_ERROR_INVALID_KIND, msptiActivityGetNextRecord(buffer, validSize, &pRecord));
    free(buffer);
}

TEST_F(ActivityUtest, GetRecordReturnsMaxLimitWhenTailSmallerThanHeader)
{
    size_t headerSize = sizeof(msptiActivity);
    uint8_t *buffer = static_cast<uint8_t *>(malloc(sizeof(msptiActivityMarker)));
    FillMarkerBuffer(buffer, 1, 0);
    msptiActivity *pRecord = nullptr;
    EXPECT_EQ(MSPTI_ERROR_MAX_LIMIT_REACHED, msptiActivityGetNextRecord(buffer, headerSize - 1, &pRecord));
    free(buffer);
}

TEST_F(ActivityUtest, GetRecordReturnsMaxLimitWhenRecordBodyTruncated)
{
    size_t headerSize = sizeof(msptiActivity);
    uint8_t *buffer = static_cast<uint8_t *>(malloc(sizeof(msptiActivityMarker)));
    FillMarkerBuffer(buffer, 1, 0);
    msptiActivity *pRecord = nullptr;
    EXPECT_EQ(MSPTI_ERROR_MAX_LIMIT_REACHED, msptiActivityGetNextRecord(buffer, headerSize, &pRecord));
    free(buffer);
}

// Fresh NULL cursor on a second buffer must restart at its first record: no cross-buffer state.
TEST_F(ActivityUtest, GetRecordDerivesCursorFromRecordAcrossBuffers)
{
    size_t recordSize = sizeof(msptiActivityMarker);
    size_t bufferSize = 2 * recordSize;
    uint8_t *bufferA = static_cast<uint8_t *>(malloc(bufferSize));
    uint8_t *bufferB = static_cast<uint8_t *>(malloc(bufferSize));
    FillMarkerBuffer(bufferA, 2, 101);
    FillMarkerBuffer(bufferB, 2, 201);
    msptiActivity *pRecordA = nullptr;
    msptiActivity *pRecordB = nullptr;

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetNextRecord(bufferA, bufferSize, &pRecordA));
    EXPECT_EQ(101, reinterpret_cast<msptiActivityMarker *>(pRecordA)->id);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetNextRecord(bufferB, bufferSize, &pRecordB));
    EXPECT_EQ(201, reinterpret_cast<msptiActivityMarker *>(pRecordB)->id);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetNextRecord(bufferA, bufferSize, &pRecordA));
    EXPECT_EQ(102, reinterpret_cast<msptiActivityMarker *>(pRecordA)->id);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetNextRecord(bufferB, bufferSize, &pRecordB));
    EXPECT_EQ(202, reinterpret_cast<msptiActivityMarker *>(pRecordB)->id);
    EXPECT_EQ(MSPTI_ERROR_MAX_LIMIT_REACHED, msptiActivityGetNextRecord(bufferA, bufferSize, &pRecordA));
    EXPECT_EQ(MSPTI_ERROR_MAX_LIMIT_REACHED, msptiActivityGetNextRecord(bufferB, bufferSize, &pRecordB));

    free(bufferA);
    free(bufferB);
}

TEST_F(ActivityUtest, MultThreadFlushAll)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserLittleBufferRequest, MassiveBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));

    std::vector<std::thread> worker;
    for (int i = 0; i < 8; i++)
    {
        worker.push_back(std::thread(RecordMassiveMarkerActivity));
    }
    for (auto &thread : worker)
    {
        if (thread.joinable())
        {
            thread.join();
        }
    }
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    EXPECT_EQ(g_total_records.load(), g_massive_records.load());
}

TEST_F(ActivityUtest, RecordWillRepeatInitActivityBufferWhenRequestBufferIsNull)
{
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserNullBufferRequest, UserNullBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    msptiActivityMarker activity;
    activity.kind = MSPTI_ACTIVITY_KIND_MARKER;
    activity.sourceKind = MSPTI_ACTIVITY_SOURCE_KIND_HOST;
    activity.timestamp = 0;
    activity.id = 0;
    activity.objectId.pt.processId = 0;
    activity.objectId.pt.threadId = 0;
    activity.name = "UserMark";
    // Record activity twice, the first time will request buffer and return null, the activity will be dropped
    Mspti::Activity::ActivityManager::GetInstance()->Record(reinterpret_cast<msptiActivity *>(&activity),
                                                            sizeof(activity));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    EXPECT_EQ(0, g_nullBufferRecords);
    // Record activity again, the second time will request buffer and return valid buffer, the activity will be recorded
    Mspti::Activity::ActivityManager::GetInstance()->Record(reinterpret_cast<msptiActivity *>(&activity),
                                                            sizeof(activity));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    EXPECT_EQ(1, g_nullBufferRecords);
}

TEST_F(ActivityUtest, ActivityBufferRecordDistinguishesBufferFullFromOtherFailures)
{
    Mspti::Activity::ActivityBuffer buffer;
    buffer.Init(SmallActivityBufferRequest);

    msptiActivityMarker activity{};
    activity.kind = MSPTI_ACTIVITY_KIND_MARKER;

    bool bufferFull = false;
    EXPECT_EQ(MSPTI_ERROR_INNER, buffer.Record(reinterpret_cast<msptiActivity *>(&activity),
                                               sizeof(g_smallActivityBuffer) + 1, bufferFull));
    EXPECT_TRUE(bufferFull);

    bufferFull = true;
    EXPECT_EQ(MSPTI_ERROR_INNER, buffer.Record(nullptr, 1, bufferFull));
    EXPECT_FALSE(bufferFull);
}

TEST_F(ActivityUtest, MsptiGetVersionReturnsInvalidParameterWhenVersionNull)
{
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiGetVersion(nullptr));
}

TEST_F(ActivityUtest, MsptiGetVersionReturnsVersionWhenModuleVersionAvailable)
{
    MOCKER_CPP(&Mspti::Common::GetCANNModuleVersion).stubs().will(returnValue(std::string("9.2.0")));
    uint32_t version = 0;
    EXPECT_EQ(MSPTI_SUCCESS, msptiGetVersion(&version));
    constexpr uint32_t EXPECTED_VERSION = 9 * 10000 + 2 * 100 + 0;
    EXPECT_EQ(EXPECTED_VERSION, version);
}

TEST_F(ActivityUtest, MsptiActivityGetStructSizeReturnsInvalidParameterWhenSizeNull)
{
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityGetStructSize(MSPTI_ACTIVITY_KIND_MARKER, 0, nullptr));
}

TEST_F(ActivityUtest, MsptiActivityGetStructSizeReturnsInvalidKindForInvalidKind)
{
    size_t size = 0;
    EXPECT_EQ(MSPTI_ERROR_INVALID_KIND, msptiActivityGetStructSize(MSPTI_ACTIVITY_KIND_INVALID, 0, &size));
    EXPECT_EQ(MSPTI_ERROR_INVALID_KIND, msptiActivityGetStructSize(MSPTI_ACTIVITY_KIND_FORCE_INT, 0, &size));
}

TEST_F(ActivityUtest, MsptiActivityGetStructSizeReturnsSizeForValidKind)
{
    size_t size = 0;
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetStructSize(MSPTI_ACTIVITY_KIND_MARKER, 0, &size));
    EXPECT_EQ(sizeof(msptiActivityMarker), size);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetStructSize(MSPTI_ACTIVITY_KIND_KERNEL, 0, &size));
    EXPECT_EQ(sizeof(msptiActivityKernel), size);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetStructSize(MSPTI_ACTIVITY_KIND_MEMCPY, 0, &size));
    EXPECT_EQ(sizeof(msptiActivityMemcpy), size);
}

TEST_F(ActivityUtest, MsptiActivityGetEnabledKindsReturnsInvalidParameterWhenCountNull)
{
    msptiActivityKind buffer[16] = {};
    uint32_t bufferSize = 16;
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityGetEnabledKinds(nullptr, buffer, &bufferSize, nullptr));
}

TEST_F(ActivityUtest, MsptiActivityGetEnabledKindsReturnsInvalidParameterWhenBufferSizeNull)
{
    msptiActivityKind buffer[16] = {};
    uint32_t count = 0;
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityGetEnabledKinds(nullptr, buffer, nullptr, &count));
}

TEST_F(ActivityUtest, MsptiActivityGetEnabledKindsContainsEnabledKind)
{
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));

    uint32_t count = 0;
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetEnabledKinds(nullptr, nullptr, nullptr, &count));
    EXPECT_GE(count, 1);

    msptiActivityKind buffer[16] = {};
    uint32_t bufferSize = 16;
    count = 0;
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetEnabledKinds(nullptr, buffer, &bufferSize, &count));
    bool foundMarker = false;
    for (uint32_t i = 0; i < count; i++)
    {
        if (buffer[i] == MSPTI_ACTIVITY_KIND_MARKER)
        {
            foundMarker = true;
            break;
        }
    }
    EXPECT_TRUE(foundMarker);

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
}

TEST_F(ActivityUtest, MsptiActivityGetNumDroppedRecordsReturnsInvalidParameterWhenDroppedNull)
{
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityGetNumDroppedRecords(nullptr, 0, nullptr));
}

TEST_F(ActivityUtest, MsptiActivityGetNumDroppedRecordsReturnsDroppedCount)
{
    size_t dropped = 0;
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityGetNumDroppedRecords(nullptr, 0, &dropped));
    EXPECT_EQ(0, dropped);
}

TEST_F(ActivityUtest, MsptiGetTimestampReturnsInvalidParameterWhenTimestampNull)
{
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiGetTimestamp(nullptr));
}

TEST_F(ActivityUtest, MsptiGetTimestampReturnsSuccess)
{
    uint64_t timestamp = 0;
    EXPECT_EQ(MSPTI_SUCCESS, msptiGetTimestamp(&timestamp));
    EXPECT_GT(timestamp, 0ULL);
}

TEST_F(ActivityUtest, MsptiActivityRegisterTimestampCallbackReturnsInvalidParameterWhenNull)
{
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER, msptiActivityRegisterTimestampCallback(nullptr));
}

TEST_F(ActivityUtest, MsptiActivityRegisterTimestampCallbackReturnsSuccess)
{
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterTimestampCallback(
                                 []() -> uint64_t { return Mspti::Common::Utils::GetClockRealTimeNs(); }));
    uint64_t timestamp = 0;
    EXPECT_EQ(MSPTI_SUCCESS, msptiGetTimestamp(&timestamp));
    EXPECT_GT(timestamp, 0ULL);
}

TEST_F(ActivityUtest, MsptiActivitySetAttributeReturnsInvalidParameterWhenValueSizeNull)
{
    uint32_t channelSize = 4 * 1024 * 1024;
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER,
              msptiActivitySetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, nullptr, &channelSize));
}

TEST_F(ActivityUtest, MsptiActivitySetAttributeReturnsInvalidParameterWhenValueNull)
{
    size_t valueSize = sizeof(uint32_t);
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER,
              msptiActivitySetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, &valueSize, nullptr));
}

TEST_F(ActivityUtest, MsptiActivitySetAttributeReturnsInvalidParameterWhenAttrInvalid)
{
    uint32_t channelSize = 4 * 1024 * 1024;
    size_t valueSize = sizeof(uint32_t);
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER,
              msptiActivitySetAttribute(MSPTI_ACTIVITY_ATTR_FORCE_INT, &valueSize, &channelSize));
}

TEST_F(ActivityUtest, MsptiActivitySetAttributeReturnsParameterSizeNotSufficientWhenSizeTooSmall)
{
    uint32_t channelSize = 4 * 1024 * 1024;
    size_t valueSize = 1;
    EXPECT_EQ(MSPTI_ERROR_PARAMETER_SIZE_NOT_SUFFICIENT,
              msptiActivitySetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, &valueSize, &channelSize));
}

TEST_F(ActivityUtest, MsptiActivitySetAttributeReturnsSuccessForChannelSize)
{
    uint32_t channelSize = 4 * 1024 * 1024;
    size_t valueSize = sizeof(channelSize);
    EXPECT_EQ(MSPTI_SUCCESS,
              msptiActivitySetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, &valueSize, &channelSize));

    uint32_t getChannelSize = 0;
    valueSize = sizeof(getChannelSize);
    EXPECT_EQ(MSPTI_SUCCESS,
              msptiActivityGetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, &valueSize, &getChannelSize));
    EXPECT_EQ(channelSize, getChannelSize);

    uint32_t defaultChannelSize = 2 * 1024 * 1024;
    valueSize = sizeof(defaultChannelSize);
    EXPECT_EQ(MSPTI_SUCCESS,
              msptiActivitySetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, &valueSize, &defaultChannelSize));
}

TEST_F(ActivityUtest, MsptiActivitySetAttributeReturnsInvalidParameterWhenChannelSizeOutOfRange)
{
    uint32_t channelSize = 1 * 1024 * 1024;
    size_t valueSize = sizeof(channelSize);
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER,
              msptiActivitySetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, &valueSize, &channelSize));

    channelSize = 11 * 1024 * 1024;
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER,
              msptiActivitySetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, &valueSize, &channelSize));
}

TEST_F(ActivityUtest, MsptiActivitySetAttributeReturnsSuccessForTimestampCallback)
{
    msptiTimestampCallbackFunc timestampCallback = []() -> uint64_t
    { return Mspti::Common::Utils::GetClockRealTimeNs(); };
    size_t valueSize = sizeof(timestampCallback);
    EXPECT_EQ(MSPTI_SUCCESS,
              msptiActivitySetAttribute(MSPTI_ACTIVITY_ATTR_TIMESTAMP_CALLBACK, &valueSize, &timestampCallback));

    msptiTimestampCallbackFunc getCallback = nullptr;
    valueSize = sizeof(getCallback);
    EXPECT_EQ(MSPTI_SUCCESS,
              msptiActivityGetAttribute(MSPTI_ACTIVITY_ATTR_TIMESTAMP_CALLBACK, &valueSize, &getCallback));
    EXPECT_EQ(timestampCallback, getCallback);

    msptiTimestampCallbackFunc nullCallback = nullptr;
    valueSize = sizeof(nullCallback);
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER,
              msptiActivitySetAttribute(MSPTI_ACTIVITY_ATTR_TIMESTAMP_CALLBACK, &valueSize, &nullCallback));
}

TEST_F(ActivityUtest, MsptiActivityGetAttributeReturnsInvalidParameterWhenValueSizeNull)
{
    uint32_t channelSize = 0;
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER,
              msptiActivityGetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, nullptr, &channelSize));
}

TEST_F(ActivityUtest, MsptiActivityGetAttributeReturnsInvalidParameterWhenValueNull)
{
    size_t valueSize = sizeof(uint32_t);
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER,
              msptiActivityGetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, &valueSize, nullptr));
}

TEST_F(ActivityUtest, MsptiActivityGetAttributeReturnsInvalidParameterWhenAttrInvalid)
{
    uint32_t channelSize = 0;
    size_t valueSize = sizeof(channelSize);
    EXPECT_EQ(MSPTI_ERROR_INVALID_PARAMETER,
              msptiActivityGetAttribute(MSPTI_ACTIVITY_ATTR_FORCE_INT, &valueSize, &channelSize));
}

TEST_F(ActivityUtest, MsptiActivityGetAttributeReturnsParameterSizeNotSufficientWhenSizeTooSmall)
{
    uint32_t channelSize = 0;
    size_t valueSize = 1;
    EXPECT_EQ(MSPTI_ERROR_PARAMETER_SIZE_NOT_SUFFICIENT,
              msptiActivityGetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, &valueSize, &channelSize));
}

TEST_F(ActivityUtest, MsptiActivityGetAttributeReturnsDefaultChannelSize)
{
    uint32_t channelSize = 0;
    size_t valueSize = sizeof(channelSize);
    EXPECT_EQ(MSPTI_SUCCESS,
              msptiActivityGetAttribute(MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE, &valueSize, &channelSize));
    EXPECT_EQ(2 * 1024 * 1024, channelSize);
}

std::atomic<uint64_t> g_thread_test_records{0};
void ThreadTestBufferComplete(uint8_t *buffer, size_t size, size_t validSize)
{
    if (validSize > 0)
    {
        msptiActivity *pRecord = NULL;
        msptiResult status = MSPTI_SUCCESS;
        do
        {
            status = msptiActivityGetNextRecord(buffer, validSize, &pRecord);
            if (status == MSPTI_SUCCESS)
            {
                g_thread_test_records++;
            }
            else if (status == MSPTI_ERROR_MAX_LIMIT_REACHED)
            {
                break;
            }
        } while (true);
    }
    free(buffer);
}

void RecordThreadTestMarkers(uint32_t num)
{
    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    msptiActivityMarker activity;
    constexpr uint64_t timeStamp = 1614659207688700;
    for (uint32_t i = 0; i < num; ++i)
    {
        activity.kind = MSPTI_ACTIVITY_KIND_MARKER;
        activity.sourceKind = MSPTI_ACTIVITY_SOURCE_KIND_HOST;
        activity.timestamp = timeStamp;
        activity.id = i;
        activity.objectId.pt.processId = 0;
        activity.objectId.pt.threadId = 0;
        activity.name = "ThreadTestMark";
        instance->Record(reinterpret_cast<msptiActivity *>(&activity), sizeof(activity));
    }
}

TEST_F(ActivityUtest, ThreadStartIsIdempotentAndDeliversRecords)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    g_thread_test_records.store(0);
    // 首次注册回调：启动管理线程
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    // 重复注册回调：StartActivityMgrThread 内部已通过 thread_run_ 去重，不得再次构造线程/崩溃
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(0));
    constexpr uint32_t num = 5;
    RecordThreadTestMarkers(num);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    // 仅一个线程在运行，记录被正确投递
    EXPECT_EQ(static_cast<uint64_t>(num), g_thread_test_records.load());

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetAllDevice());
}

TEST_F(ActivityUtest, ResetAllDeviceDoesNotResetActivitySwitches)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    EXPECT_TRUE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));

    // 职责澄清：ResetAllDevice 仅负责 StopDevProfTask，不负责停止管理线程或清零开关；
    // 清零开关与线程生命周期归 CallbackManager::UnInit -> StopActivityMgrThread
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetAllDevice());
    EXPECT_TRUE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));

    // 验证 StopActivityMgrThread 才会清零开关
    instance->StopActivityMgrThread();
    EXPECT_FALSE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));

    // 为后续用例恢复现场：重新启动线程
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
}

TEST_F(ActivityUtest, RestartAfterStopDeliversRecords)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    g_thread_test_records.store(0);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(0));
    RecordThreadTestMarkers(3);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    EXPECT_EQ(3ull, g_thread_test_records.load());

    // 通过 StopActivityMgrThread 停止管理线程（职责归 CallbackManager::UnInit），而非 ResetAllDevice
    instance->StopActivityMgrThread();
    EXPECT_FALSE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));

    // 重新注册应再次启动线程（验证 Start 幂等与先置标志后构造的修复）
    g_thread_test_records.store(0);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(0));
    RecordThreadTestMarkers(4);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    EXPECT_EQ(4ull, g_thread_test_records.load());

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetAllDevice());
    instance->StopActivityMgrThread();
}

TEST_F(ActivityUtest, DoubleResetAllDeviceIsSafe)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    // 连续两次 ResetAllDevice：仅 StopDevProfTask，不得崩溃，且不影响开关（开关由 Stop 负责）
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetAllDevice());
    EXPECT_TRUE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetAllDevice());
    EXPECT_TRUE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    instance->StopActivityMgrThread();
}

TEST_F(ActivityUtest, StartStopThreadIsIdempotentAndResetClearsBothSwitchArrays)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    instance->StopActivityMgrThread();
    EXPECT_FALSE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_FALSE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_KERNEL));

    // 首次 Start：通过 RegisterCallbacks 间接触发
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_KERNEL));
    EXPECT_TRUE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_TRUE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_KERNEL));

    // 二次 Stop 幂等：第一次清开关，第二次走 early-return 分支不崩溃
    instance->StopActivityMgrThread();
    EXPECT_FALSE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_FALSE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_KERNEL));
    instance->StopActivityMgrThread();
    EXPECT_FALSE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));

    // 重启后再次幂等 Start
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_TRUE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));
    instance->StartActivityMgrThread();  // 已运行应直接 return
    EXPECT_TRUE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    instance->StopActivityMgrThread();
}

TEST_F(ActivityUtest, ConcurrentStopIsSafeAndDoesNotDeadlock)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_TRUE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));

    constexpr int kThreads = 8;
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int i = 0; i < kThreads; ++i)
    {
        workers.emplace_back([instance]() { instance->StopActivityMgrThread(); });
    }
    for (auto &t : workers)
    {
        if (t.joinable())
        {
            t.join();
        }
    }
    EXPECT_FALSE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));
    // 再次启动应成功：验证 Stop 后线程资源已释放，不残留 joinable
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_TRUE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    instance->StopActivityMgrThread();
}

TEST_F(ActivityUtest, ConcurrentStartIsSafe)
{
    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    instance->StopActivityMgrThread();
    constexpr int kThreads = 8;
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int i = 0; i < kThreads; ++i)
    {
        workers.emplace_back([instance]() { instance->StartActivityMgrThread(); });
    }
    for (auto &t : workers)
    {
        if (t.joinable())
        {
            t.join();
        }
    }
    // 仅一个线程实际创建，回调链仍可投递
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    g_thread_test_records.store(0);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(0));
    RecordThreadTestMarkers(2);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    EXPECT_EQ(2ull, g_thread_test_records.load());
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetAllDevice());
    instance->StopActivityMgrThread();
}

TEST_F(ActivityUtest, GetAllValidDeviceReturnsSnapshotIsolation)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    // 清理残留 device，再设置 0/1
    instance->ResetAllDevice();
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(0));
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(1));
    auto snapshot = instance->GetAllValidDevice();
    EXPECT_EQ(2u, snapshot.size());
    EXPECT_TRUE(snapshot.find(0) != snapshot.end());
    EXPECT_TRUE(snapshot.find(1) != snapshot.end());
    // 篡改快照不应影响内部
    snapshot.insert(99);
    auto snapshot2 = instance->GetAllValidDevice();
    EXPECT_EQ(2u, snapshot2.size());
    EXPECT_TRUE(snapshot2.find(99) == snapshot2.end());

    instance->ResetAllDevice();
    // ResetAllDevice 在新语义下不清空 devices_，仅 StopDevProfTask；此处仅验证不崩溃
    auto snapshot3 = instance->GetAllValidDevice();
    EXPECT_GE(snapshot3.size(), 0u);
    instance->StopActivityMgrThread();
}

TEST_F(ActivityUtest, FlushAllWithNoBufferDoesNotCrashAndJoinWorkThreads)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    // 未 Record 直接 Flush 不应崩溃，且 JoinWorkThreads 清空 work_thread_
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    instance->StopActivityMgrThread();
}

namespace
{
std::atomic<int> g_flushCallbackInvocation{0};
std::atomic<int> g_flushCallbackRecords{0};
std::atomic<bool> g_recordFinishedInCallback{false};
std::atomic<int> g_recordResultInCallback{MSPTI_ERROR_INNER};
std::thread g_recordThread;

void FlushCallbackLockFreeProbe(uint8_t *buffer, size_t size, size_t validSize)
{
    int count = 0;
    if (validSize > 0)
    {
        msptiActivity *pRecord = nullptr;
        msptiResult status = MSPTI_SUCCESS;
        do
        {
            status = msptiActivityGetNextRecord(buffer, validSize, &pRecord);
            if (status == MSPTI_SUCCESS)
            {
                count++;
            }
            else if (status == MSPTI_ERROR_MAX_LIMIT_REACHED)
            {
                break;
            }
        } while (true);
    }
    g_flushCallbackRecords.fetch_add(count);
    if (g_flushCallbackInvocation.fetch_add(1) == 0)
    {
        // 在完成回调中通过其它线程调用 Record：若 FlushAll 持 buf_mtx_ 调用回调，
        // 该 Record 会被阻塞直到回调返回。
        auto result = std::make_shared<std::promise<msptiResult>>();
        auto future = result->get_future();
        g_recordThread = std::thread(
            [result]()
            {
                msptiActivityMarker activity{};
                activity.kind = MSPTI_ACTIVITY_KIND_MARKER;
                activity.sourceKind = MSPTI_ACTIVITY_SOURCE_KIND_HOST;
                activity.timestamp = 1614659207688700;
                activity.name = "RecordInCallback";
                result->set_value(Mspti::Activity::ActivityManager::GetInstance()->Record(
                    reinterpret_cast<msptiActivity *>(&activity), sizeof(activity)));
            });
        if (future.wait_for(std::chrono::milliseconds(1000)) == std::future_status::ready)
        {
            g_recordFinishedInCallback.store(true);
            g_recordResultInCallback.store(static_cast<int>(future.get()));
        }
    }
    free(buffer);
}
}  // namespace

TEST_F(ActivityUtest, FlushAllCompleteCallbackAndBufferReleaseRunOutsideBufMutex)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    // 清理历史残留缓冲，确保后续首个完成回调对应 cur_buf_ 路径
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    g_flushCallbackInvocation.store(0);
    g_flushCallbackRecords.store(0);
    g_recordFinishedInCallback.store(false);
    g_recordResultInCallback.store(MSPTI_ERROR_INNER);

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, FlushCallbackLockFreeProbe));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    RecordThreadTestMarkers(1);
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    if (g_recordThread.joinable())
    {
        g_recordThread.join();
    }

    // 回调未持 buf_mtx_：回调内其它线程的 Record 应在回调返回前完成
    EXPECT_TRUE(g_recordFinishedInCallback.load());
    EXPECT_EQ(MSPTI_SUCCESS, g_recordResultInCallback.load());
    EXPECT_EQ(1, g_flushCallbackRecords.load());

    // 回调期间新写入的记录位于新 buffer，再次 flush 后应投递且不重复
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    EXPECT_EQ(2, g_flushCallbackRecords.load());

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
    instance->StopActivityMgrThread();
}

TEST_F(ActivityUtest, ReapWorkThreadsAcrossManyFullBuffersKeepsAllRecords)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    g_massive_records.store(0);
    g_total_records.store(0);
    // 1KB 小 buffer：少量 Record 即可写满，管理线程会被反复唤醒派发 work 线程；
    // 每次派发前 Run() 都会调用 ReapWorkThreads() 回收上一轮已完成的线程。
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserLittleBufferRequest, MassiveBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));

    constexpr uint32_t rounds = 10;
    constexpr uint32_t perRound = 200;
    for (uint32_t r = 0; r < rounds; ++r)
    {
        RecordThreadTestMarkers(perRound);
        g_total_records += perRound;
        // 留出时间让管理线程唤醒并派发 / 回收 work 线程
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityFlushAll(1));
    // ReapWorkThreads 回收线程时不得丢失或重复记录
    EXPECT_EQ(g_total_records.load(), g_massive_records.load());
    EXPECT_GT(g_massive_records.load(), 0ull);

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_MARKER));
}

TEST_F(ActivityUtest, CallbackManagerInitUnInitDrivesActivityThreadLifecycle)
{
    // 验证 callback_manager.cpp 新增的 Init->Start / UnInit->Stop 链路
    auto am = Mspti::Activity::ActivityManager::GetInstance();
    am->StopActivityMgrThread();
    EXPECT_FALSE(am->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));

    msptiSubscriberHandle sub = nullptr;
    setenv("LD_PRELOAD", MsptiTest::GetLdPreloadLibPath().c_str(), 1);
    auto cb = [](void *, msptiCallbackDomain, msptiCallbackId, const msptiCallbackData *) {};
    EXPECT_EQ(MSPTI_SUCCESS, msptiSubscribe(&sub, cb, nullptr));
    // Init 已 Start 线程：此时 Register 回调应走幂等分支
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityRegisterCallbacks(UserBufferRequest, ThreadTestBufferComplete));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER));
    EXPECT_TRUE(am->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));

    EXPECT_EQ(MSPTI_SUCCESS, msptiUnsubscribe(sub));
    // UnInit 已 Stop 线程并 Reset 开关
    EXPECT_FALSE(am->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_MARKER));
    // 二次 UnInit 幂等
    EXPECT_EQ(MSPTI_SUCCESS, msptiUnsubscribe(sub));
    am->StopActivityMgrThread();
}

TEST_F(ActivityUtest, ResetDeviceRemovesSingleDeviceAndStopsProfTask)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    constexpr uint32_t kDev = 7;
    // 前置清理，保证用例独立
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDev));
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(kDev));
    EXPECT_TRUE(instance->GetAllValidDevice().find(kDev) != instance->GetAllValidDevice().end());

    // 对应 MsprofDeviceStateImpl isOpen=false 分支：关闭该 device 的采集
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDev));
    EXPECT_TRUE(instance->GetAllValidDevice().find(kDev) == instance->GetAllValidDevice().end());
}

TEST_F(ActivityUtest, ResetDeviceKeepsOtherDevicesRunning)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    constexpr uint32_t kDevA = 9;
    constexpr uint32_t kDevB = 10;
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDevA));
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDevB));
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(kDevA));
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(kDevB));

    // 只关闭其中一个，另一个不受影响
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDevA));
    auto snapshot = instance->GetAllValidDevice();
    EXPECT_TRUE(snapshot.find(kDevA) == snapshot.end());
    EXPECT_TRUE(snapshot.find(kDevB) != snapshot.end());

    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDevB));
}

TEST_F(ActivityUtest, ResetDeviceOnUnknownDeviceIsSafe)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    constexpr uint32_t kUnknown = 9999;
    auto snapshotBefore = instance->GetAllValidDevice();
    EXPECT_TRUE(snapshotBefore.find(kUnknown) == snapshotBefore.end());

    // 未 Set 过的 device 直接 Reset 应幂等成功，且不影响已有快照
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kUnknown));
    auto snapshotAfter = instance->GetAllValidDevice();
    EXPECT_EQ(snapshotBefore.size(), snapshotAfter.size());
    EXPECT_TRUE(snapshotAfter.find(kUnknown) == snapshotAfter.end());
}

TEST_F(ActivityUtest, DoubleResetDeviceIsSafe)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    constexpr uint32_t kDev = 8;
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDev));
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(kDev));
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDev));
    // 第二次 Reset 走 device 不存在分支，不得崩溃
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDev));
    EXPECT_TRUE(instance->GetAllValidDevice().find(kDev) == instance->GetAllValidDevice().end());
}

TEST_F(ActivityUtest, UnRegisterKernelReturnsImmediatelyWhenNoPendingKernels)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    // Fast path: no pending -> exactly one initial flush, no retry flush.
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::FlushDevProfData).expects(exactly(1)).will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Common::ContextManager::GetChipType)
        .stubs()
        .will(returnValue(Mspti::Common::PlatformType::CHIP_910B));
    // First poll returns 0: break immediately without retry flush.
    MOCKER_CPP(&Mspti::Parser::KernelParser::GetPendingKernelCount).stubs().will(returnValue(static_cast<int64_t>(0)));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    constexpr uint32_t kDev = 77;
    // Drain devices leaked by earlier tests: flush loops iterate all valid devices,
    // so the exact-count assertions below require exactly one device from here on.
    for (auto dev : instance->GetAllValidDevice())
    {
        EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(dev));
    }
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDev));
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(kDev));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_KERNEL));

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_KERNEL));
    EXPECT_FALSE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_KERNEL));

    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDev));
    // Verify FlushDevProfData call count: failure means unexpected retry (or missing initial flush).
    GlobalMockObject::verify();
}

TEST_F(ActivityUtest, UnRegisterKernelRetriesFlushWhenPendingKernelsRemain)
{
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StartDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::StopDevProfTask).stubs().will(returnValue(MSPTI_SUCCESS));
    // Slow path: pending never drains -> 1 initial flush + one retry flush per iteration.
    MOCKER_CPP(&Mspti::Ascend::DevTaskManager::FlushDevProfData)
        .expects(exactly(1 + Mspti::Activity::ActivityManager::FLUSH_RETRY_MAX_COUNT))
        .will(returnValue(MSPTI_SUCCESS));
    MOCKER_CPP(&Mspti::Common::ContextManager::GetChipType)
        .stubs()
        .will(returnValue(Mspti::Common::PlatformType::CHIP_910B));
    // Pending never drains: exhaust all retries then give up.
    MOCKER_CPP(&Mspti::Parser::KernelParser::GetPendingKernelCount).stubs().will(returnValue(static_cast<int64_t>(1)));

    auto instance = Mspti::Activity::ActivityManager::GetInstance();
    constexpr uint32_t kDev = 77;
    // Drain devices leaked by earlier tests: flush loops iterate all valid devices,
    // so the exact-count assertions below require exactly one device from here on.
    for (auto dev : instance->GetAllValidDevice())
    {
        EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(dev));
    }
    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDev));
    EXPECT_EQ(MSPTI_SUCCESS, instance->SetDevice(kDev));
    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityEnable(MSPTI_ACTIVITY_KIND_KERNEL));

    EXPECT_EQ(MSPTI_SUCCESS, msptiActivityDisable(MSPTI_ACTIVITY_KIND_KERNEL));
    EXPECT_FALSE(instance->IsActivityKindEnable(MSPTI_ACTIVITY_KIND_KERNEL));

    EXPECT_EQ(MSPTI_SUCCESS, instance->ResetDevice(kDev));
    // Verify retry behavior by flush call count instead of wall-clock sleep time.
    GlobalMockObject::verify();
}
}  // namespace
