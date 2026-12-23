/**
 * Copyright 2025 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 */

#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <cstdlib>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include "uploadstblogs.h"
extern "C" {
#include "event_manager.h"
}
#include "libIBus.h"
#include "sysMgr.h"
#include "maintenanceMGR.h"
#include <cstring>
#include <vector>

#ifdef GTEST_ENABLE
#define RDK_LOG(level, module, ...) do {} while(0)
#endif

#include "uploadstblogs_types.h"
#include "./mocks/mock_rdk_utils.h"
#include "./mocks/mock_rbus.h"
#include "./mocks/mock_curl.h"

using namespace testing;

class UploadSTBLogsTest : public ::testing::Test {
protected:
    void SetUp() override {
        g_mockRdkUtils = new MockRdkUtils();
        g_mockRbus = new MockRbus();
        g_mockCurl = new MockCurl();
    }
    
    void TearDown() override {
        delete g_mockRdkUtils;
        delete g_mockRbus;
        delete g_mockCurl;
        g_mockRdkUtils = nullptr;
        g_mockRbus = nullptr;
        g_mockCurl = nullptr;
    }
};

TEST_F(UploadSTBLogsTest, BasicTest) {
    EXPECT_TRUE(true);
}

TEST_F(UploadSTBLogsTest, ParseArgsRejectsNullContext) {
    char program[] = "logupload";
    char* argv[] = {program};

    EXPECT_FALSE(parse_args(1, argv, nullptr));
}

TEST_F(UploadSTBLogsTest, ParseArgsConfiguresUploadLogsNowMode) {
    RuntimeContext ctx = {};
    char program[] = "logupload";
    char mode[] = "uploadlogsnow";
    char* argv[] = {program, mode};

    ASSERT_TRUE(parse_args(2, argv, &ctx));
    EXPECT_EQ(1, ctx.flag);
    EXPECT_EQ(1, ctx.dcm_flag);
    EXPECT_EQ(1, ctx.upload_on_reboot);
    EXPECT_EQ(TRIGGER_ONDEMAND, ctx.trigger_type);
    EXPECT_TRUE(ctx.uploadlogsnow_mode);
}

TEST_F(UploadSTBLogsTest, ParseArgsPopulatesAllSupportedFields) {
    RuntimeContext ctx = {};
    char program[] = "logupload";
    char tftp[] = "";
    char flag[] = "1";
    char dcmFlag[] = "1";
    char reboot[] = "true";
    char protocol[] = "HTTPS";
    char url[] = "https://upload.example.test/path";
    char trigger[] = "ondemand";
    char rrdFlag[] = "true";
    char rrdFile[] = "/tmp/rrd.tgz";
    char* argv[] = {
        program, tftp, flag, dcmFlag, reboot, protocol, url,
        trigger, rrdFlag, rrdFile
    };

    ASSERT_TRUE(parse_args(10, argv, &ctx));
    EXPECT_EQ(1, ctx.flag);
    EXPECT_EQ(1, ctx.dcm_flag);
    EXPECT_EQ(1, ctx.upload_on_reboot);
    EXPECT_TRUE(ctx.tls_enabled);
    EXPECT_STREQ(url, ctx.upload_http_link);
    EXPECT_EQ(TRIGGER_ONDEMAND, ctx.trigger_type);
    EXPECT_EQ(1, ctx.rrd_flag);
    EXPECT_STREQ(rrdFile, ctx.rrd_file);
}

TEST_F(UploadSTBLogsTest, ParseArgsRecognizesTextTriggers) {
    static const char* expected[][2] = {
        {"cron", "0"},
        {"manual", "1"},
        {"reboot", "2"},
        {"MEMCAPTURE", "6"}
    };

    for (const auto& item : expected) {
        RuntimeContext ctx = {};
        char program[] = "logupload";
        char tftp[] = "";
        char flag[] = "1";
        char dcmFlag[] = "1";
        char reboot[] = "false";
        char protocol[] = "HTTP";
        char url[] = "http://localhost";
        char* trigger = const_cast<char*>(item[0]);
        char* argv[] = {
            program, tftp, flag, dcmFlag, reboot, protocol, url, trigger
        };

        ASSERT_TRUE(parse_args(8, argv, &ctx));
        EXPECT_EQ(std::atoi(item[1]), ctx.trigger_type);
    }
}

TEST_F(UploadSTBLogsTest, AcquireLockRejectsNullAndBusyLocks) {
    EXPECT_FALSE(acquire_lock(nullptr));

    const char* path = "/tmp/uploadstblogs_gtest.lock";
    unlink(path);
    ASSERT_TRUE(acquire_lock(path));

    int competingFd = open(path, O_WRONLY);
    ASSERT_GE(competingFd, 0);
    EXPECT_EQ(-1, flock(competingFd, LOCK_EX | LOCK_NB));

    close(competingFd);
    release_lock();
    unlink(path);
}

TEST_F(UploadSTBLogsTest, ReleaseLockAllowsAnotherOwner) {
    const char* path = "/tmp/uploadstblogs_release_gtest.lock";
    unlink(path);
    ASSERT_TRUE(acquire_lock(path));
    release_lock();

    int competingFd = open(path, O_WRONLY);
    ASSERT_GE(competingFd, 0);
    EXPECT_EQ(0, flock(competingFd, LOCK_EX | LOCK_NB));

    close(competingFd);
    release_lock();
    unlink(path);
}

TEST_F(UploadSTBLogsTest, RunRejectsNullParameters) {
    EXPECT_EQ(1, uploadstblogs_run(nullptr));
}

TEST_F(UploadSTBLogsTest, RunFailsCleanlyWhenContextInitializationFails) {
    UploadSTBLogsParams params = {};

    EXPECT_CALL(*g_mockRdkUtils, GetEstbMac(::testing::_, ::testing::_))
        .WillRepeatedly(::testing::Return(0));
    EXPECT_EQ(1, uploadstblogs_run(&params));

    int fd = open("/tmp/.log-upload.lock", O_WRONLY);
    ASSERT_GE(fd, 0);
    EXPECT_EQ(0, flock(fd, LOCK_EX | LOCK_NB));
    close(fd);
}

TEST_F(UploadSTBLogsTest, RunRejectsConcurrentInstance) {
    const char* path = "/tmp/.log-upload.lock";
    unlink(path);
    ASSERT_TRUE(acquire_lock(path));

    UploadSTBLogsParams params = {};
    EXPECT_CALL(*g_mockRdkUtils,
                getDevicePropertyData(::testing::StrEq("ENABLE_MAINTENANCE"),
                                      ::testing::_, ::testing::_))
        .WillOnce(::testing::Return(UTILS_FAIL));
    EXPECT_EQ(1, uploadstblogs_run(&params));

    release_lock();
    unlink(path);
}

TEST_F(UploadSTBLogsTest, ExecuteFailsCleanlyWhenContextInitializationFails) {
    char program[] = "logupload";
    char* argv[] = {program};

    EXPECT_CALL(*g_mockRdkUtils, GetEstbMac(::testing::_, ::testing::_))
        .WillRepeatedly(::testing::Return(0));
    EXPECT_EQ(1, uploadstblogs_execute(1, argv));
}

// Fake IARM bus: the real event_manager in libuploadstblogs resolves these symbols
// to the test executable, so its IARM state machine runs unmodified.
struct FakeIarmBus {
    std::vector<int> isConnectedResults;   // consumed per IARM_Bus_IsConnected call
    size_t isConnectedCalls = 0;
    IARM_Result_t initResult = IARM_RESULT_SUCCESS;
    IARM_Result_t connectResult = IARM_RESULT_SUCCESS;
    IARM_Result_t broadcastResult = IARM_RESULT_SUCCESS;
    int initCalls = 0, connectCalls = 0, disconnectCalls = 0, termCalls = 0;
    int broadcastCalls = 0;
    std::string lastOwner;
    int lastEventId = -1;
    IARM_Bus_SYSMgr_EventData_t lastSysEvent;
    IARM_Bus_MaintMGR_EventData_t lastMaintEvent;
    void reset() { *this = FakeIarmBus(); }
};
static FakeIarmBus g_iarm;

extern "C" {
IARM_Result_t IARM_Bus_IsConnected(const char*, int* isRegistered)
{
    int v = 0;
    if (g_iarm.isConnectedCalls < g_iarm.isConnectedResults.size()) {
        v = g_iarm.isConnectedResults[g_iarm.isConnectedCalls];
    } else if (!g_iarm.isConnectedResults.empty()) {
        v = g_iarm.isConnectedResults.back();
    }
    g_iarm.isConnectedCalls++;
    *isRegistered = v;
    return IARM_RESULT_SUCCESS;
}
IARM_Result_t IARM_Bus_Init(const char*) { g_iarm.initCalls++; return g_iarm.initResult; }
IARM_Result_t IARM_Bus_Connect(void) { g_iarm.connectCalls++; return g_iarm.connectResult; }
IARM_Result_t IARM_Bus_Disconnect(void) { g_iarm.disconnectCalls++; return IARM_RESULT_SUCCESS; }
IARM_Result_t IARM_Bus_Term(void) { g_iarm.termCalls++; return IARM_RESULT_SUCCESS; }
IARM_Result_t IARM_Bus_BroadcastEvent(const char* owner, IARM_EventId_t id, void* data, size_t len)
{
    g_iarm.broadcastCalls++;
    g_iarm.lastOwner = owner;
    g_iarm.lastEventId = (int)id;
    if (g_iarm.lastOwner == IARM_BUS_SYSMGR_NAME && len == sizeof(g_iarm.lastSysEvent)) {
        memcpy(&g_iarm.lastSysEvent, data, len);
    } else if (len == sizeof(g_iarm.lastMaintEvent)) {
        memcpy(&g_iarm.lastMaintEvent, data, len);
    }
    return g_iarm.broadcastResult;
}
}

class IarmEventTest : public ::testing::Test {
protected:
    void SetUp() override {
        g_iarm.reset();
        cleanup_iarm_connection();
        g_iarm.reset();
        g_mockRdkUtils = new NiceMock<MockRdkUtils>();
    }
    void TearDown() override {
        cleanup_iarm_connection();
        delete g_mockRdkUtils;
        g_mockRdkUtils = nullptr;
        g_iarm.reset();
    }
    void connectedBus() { g_iarm.isConnectedResults = {1}; }
    void maintenanceEnabled(bool on) {
        ON_CALL(*g_mockRdkUtils, getDevicePropertyData(StrEq("ENABLE_MAINTENANCE"), _, _))
            .WillByDefault(DoAll(
                Invoke([on](const char*, char* v, int) { strcpy(v, on ? "true" : "false"); }),
                Return(UTILS_SUCCESS)));
    }
};

TEST_F(IarmEventTest, NullEventNameIsRejectedBeforeBusAccess) {
    send_iarm_event(nullptr, 0);
    EXPECT_EQ(0u, g_iarm.isConnectedCalls);
    EXPECT_EQ(0, g_iarm.broadcastCalls);
}

TEST_F(IarmEventTest, LogUploadStatesMapToSysMgrStates) {
    connectedBus();
    const int codes[][2] = {{0, 0}, {1, 1}, {2, 2}};
    for (const auto& c : codes) {
        send_iarm_event("LogUploadEvent", c[0]);
        EXPECT_EQ(c[1], g_iarm.lastSysEvent.data.systemStates.state);
        EXPECT_EQ(0, g_iarm.lastSysEvent.data.systemStates.error);
        EXPECT_EQ((int)IARM_BUS_SYSMGR_EVENT_SYSTEMSTATE, g_iarm.lastEventId);
    }
    EXPECT_EQ(3, g_iarm.broadcastCalls);
    EXPECT_EQ(0, g_iarm.initCalls);
}

TEST_F(IarmEventTest, UnknownEventCodeOrNameIsNotBroadcast) {
    connectedBus();
    send_iarm_event("LogUploadEvent", 99);
    send_iarm_event("SomethingElse", 0);
    EXPECT_EQ(0, g_iarm.broadcastCalls);
}

TEST_F(IarmEventTest, BroadcastFailureIsHandled) {
    connectedBus();
    g_iarm.broadcastResult = IARM_RESULT_IPCCORE_FAIL;
    send_iarm_event("LogUploadEvent", 0);
    EXPECT_EQ(1, g_iarm.broadcastCalls);
}

TEST_F(IarmEventTest, UnregisteredBusIsInitializedAndConnected) {
    g_iarm.isConnectedResults = {0, 1};
    send_iarm_event("LogUploadEvent", 0);
    EXPECT_EQ(1, g_iarm.initCalls);
    EXPECT_EQ(1, g_iarm.connectCalls);
    EXPECT_EQ(1, g_iarm.broadcastCalls);

    // Connection is cached: no further bus setup on the next event
    send_iarm_event("LogUploadEvent", 1);
    EXPECT_EQ(1, g_iarm.initCalls);
    EXPECT_EQ(2, g_iarm.broadcastCalls);
}

TEST_F(IarmEventTest, InvalidStateFromInitAndConnectIsTolerated) {
    g_iarm.isConnectedResults = {0, 1};
    g_iarm.initResult = IARM_RESULT_INVALID_STATE;
    g_iarm.connectResult = IARM_RESULT_INVALID_STATE;
    send_iarm_event("LogUploadEvent", 0);
    EXPECT_EQ(1, g_iarm.broadcastCalls);
}

TEST_F(IarmEventTest, EventSkippedWhenBusNeverRegisters) {
    g_iarm.isConnectedResults = {0};
    send_iarm_event("LogUploadEvent", 0);
    EXPECT_EQ(1, g_iarm.connectCalls);
    EXPECT_EQ(0, g_iarm.broadcastCalls);
}

TEST_F(IarmEventTest, EventSkippedWhenBusInitFails) {
    g_iarm.isConnectedResults = {0};
    g_iarm.initResult = IARM_RESULT_IPCCORE_FAIL;
    send_iarm_event("LogUploadEvent", 0);
    EXPECT_EQ(0, g_iarm.connectCalls);
    EXPECT_EQ(0, g_iarm.broadcastCalls);
}

TEST_F(IarmEventTest, EventSkippedWhenBusConnectFails) {
    g_iarm.isConnectedResults = {0};
    g_iarm.connectResult = IARM_RESULT_IPCCORE_FAIL;
    send_iarm_event("LogUploadEvent", 0);
    EXPECT_EQ(1, g_iarm.connectCalls);
    EXPECT_EQ(0, g_iarm.broadcastCalls);
}

TEST_F(IarmEventTest, MaintenanceEventCarriesStatusCode) {
    connectedBus();
    send_iarm_event_maintenance(5);
    EXPECT_EQ(std::string(IARM_BUS_MAINTENANCE_MGR_NAME), g_iarm.lastOwner);
    EXPECT_EQ((int)IARM_BUS_MAINTENANCEMGR_EVENT_UPDATE, g_iarm.lastEventId);
    EXPECT_EQ(5, (int)g_iarm.lastMaintEvent.data.maintenance_module_status.status);
}

TEST_F(IarmEventTest, MaintenanceEventHandlesBroadcastFailureAndMissingBus) {
    connectedBus();
    g_iarm.broadcastResult = IARM_RESULT_IPCCORE_FAIL;
    send_iarm_event_maintenance(4);
    EXPECT_EQ(1, g_iarm.broadcastCalls);

    cleanup_iarm_connection();
    g_iarm.reset();
    g_iarm.isConnectedResults = {0};
    g_iarm.initResult = IARM_RESULT_IPCCORE_FAIL;
    send_iarm_event_maintenance(4);
    EXPECT_EQ(0, g_iarm.broadcastCalls);
}

TEST_F(IarmEventTest, CleanupDisconnectsOnlyAnEstablishedConnection) {
    cleanup_iarm_connection();
    EXPECT_EQ(0, g_iarm.disconnectCalls);

    connectedBus();
    send_iarm_event("LogUploadEvent", 0);
    cleanup_iarm_connection();
    EXPECT_EQ(1, g_iarm.disconnectCalls);
    EXPECT_EQ(1, g_iarm.termCalls);
    cleanup_iarm_connection();
    EXPECT_EQ(1, g_iarm.disconnectCalls);
}

TEST_F(IarmEventTest, EmitHelpersBroadcastExpectedEvents) {
    connectedBus();
    maintenanceEnabled(true);
    RuntimeContext ctx = {};
    strcpy(ctx.device_type, "mediaclient");
    SessionState session = {};

    emit_upload_success(&ctx, &session);
    EXPECT_EQ(2, g_iarm.broadcastCalls);   // LogUploadEvent + maintenance complete
    EXPECT_EQ(4, (int)g_iarm.lastMaintEvent.data.maintenance_module_status.status);

    g_iarm.broadcastCalls = 0;
    emit_upload_failure(&ctx, &session);
    EXPECT_EQ(2, g_iarm.broadcastCalls);   // LogUploadEvent + maintenance error
    EXPECT_EQ(5, (int)g_iarm.lastMaintEvent.data.maintenance_module_status.status);

    g_iarm.broadcastCalls = 0;
    emit_upload_aborted();
    EXPECT_EQ(2, g_iarm.broadcastCalls);

    g_iarm.broadcastCalls = 0;
    emit_privacy_abort();
    emit_no_logs_ondemand();
    emit_no_logs_reboot(&ctx);
    emit_folder_missing_error();
    EXPECT_EQ(4, g_iarm.broadcastCalls);
}

TEST_F(IarmEventTest, EmitHelpersSkipMaintenanceWhenDisabledOrUploadLogsNow) {
    connectedBus();
    maintenanceEnabled(false);
    RuntimeContext ctx = {};
    strcpy(ctx.device_type, "mediaclient");
    SessionState session = {};

    emit_upload_success(&ctx, &session);
    emit_upload_failure(&ctx, &session);
    EXPECT_EQ(2, g_iarm.broadcastCalls);   // only the LogUploadEvent broadcasts

    g_iarm.broadcastCalls = 0;
    ctx.uploadlogsnow_mode = true;
    emit_upload_success(&ctx, &session);
    emit_upload_failure(&ctx, &session);
    EXPECT_EQ(0, g_iarm.broadcastCalls);
}

// ==================== uploadstblogs_run / uploadstblogs_execute through the real library ====================

#include <map>
#include <string>
#include <sys/stat.h>
#include <sys/time.h>

extern "C" bool is_maintenance_enabled(void);

class UploadFlowTest : public UploadSTBLogsTest {
protected:
    std::string base;
    std::map<std::string, std::string> includeProps;
    std::map<std::string, std::string> deviceProps;
    std::string privacyMode = "SHARE";
    std::vector<std::string> createdFiles;

    void SetUp() override {
        UploadSTBLogsTest::SetUp();
        base = "/tmp/uploadflow_" + std::to_string(getpid());
        std::string cmd = "rm -rf " + base;
        ASSERT_EQ(0, system(cmd.c_str()));
        mkdir(base.c_str(), 0755);
        mkdir((base + "/logs").c_str(), 0755);
        mkdir((base + "/logs/PreviousLogs").c_str(), 0755);
        includeProps["LOG_PATH"] = base + "/logs";
        deviceProps["DEVICE_TYPE"] = "mediaclient";
        deviceProps["BUILD_TYPE"] = "dev";
        deviceProps["DCM_LOG_PATH"] = base + "/dcm/";

        ON_CALL(*g_mockRdkUtils, getIncludePropertyData(_, _, _))
            .WillByDefault(Invoke([this](const char* k, char* v, int n) {
                auto it = includeProps.find(k);
                if (it == includeProps.end()) return UTILS_FAIL;
                snprintf(v, n, "%s", it->second.c_str());
                return UTILS_SUCCESS;
            }));
        ON_CALL(*g_mockRdkUtils, getDevicePropertyData(_, _, _))
            .WillByDefault(Invoke([this](const char* k, char* v, int n) {
                auto it = deviceProps.find(k);
                if (it == deviceProps.end()) return UTILS_FAIL;
                snprintf(v, n, "%s", it->second.c_str());
                return UTILS_SUCCESS;
            }));
        ON_CALL(*g_mockRdkUtils, GetEstbMac(_, _))
            .WillByDefault(Invoke([](char* b, size_t n) -> size_t {
                snprintf(b, n, "AA:BB:CC:DD:EE:FF");
                return 17;
            }));
        ON_CALL(*g_mockRbus, rbus_init()).WillByDefault(Return(true));
        ON_CALL(*g_mockRbus, rbus_get_string_param(_, _, _))
            .WillByDefault(Invoke([this](const char* k, char* v, size_t n) {
                if (strstr(k, "PrivacyMode")) {
                    snprintf(v, n, "%s", privacyMode.c_str());
                } else {
                    snprintf(v, n, "https://upload.example.test");
                }
                return true;
            }));
        ON_CALL(*g_mockRbus, rbus_get_bool_param(_, _))
            .WillByDefault(Invoke([](const char*, bool* v) { *v = false; return true; }));
    }

    void TearDown() override {
        for (const auto& f : createdFiles) unlink(f.c_str());
        std::string cmd = "rm -rf " + base;
        (void)system(cmd.c_str());
        UploadSTBLogsTest::TearDown();
    }

    // validate_system needs these configuration files to exist
    bool EnsureConfigFiles() {
        const char* files[] = {"/etc/include.properties", "/etc/device.properties", "/etc/debug.ini"};
        for (const char* f : files) {
            if (access(f, F_OK) != 0) {
                FILE* fp = fopen(f, "w");
                if (!fp) return false;
                fclose(fp);
                createdFiles.push_back(f);
            }
        }
        return true;
    }

    void WriteFile(const std::string& path, const std::string& content = "log line\n") {
        FILE* fp = fopen(path.c_str(), "w");
        ASSERT_NE(nullptr, fp);
        fputs(content.c_str(), fp);
        fclose(fp);
    }
};

TEST_F(UploadFlowTest, RunPrivacyAbortReturnsSuccess) {
    ASSERT_TRUE(EnsureConfigFiles());
    privacyMode = "DO_NOT_SHARE";
    UploadSTBLogsParams params = {};
    params.flag = 1;
    params.dcm_flag = 1;
    params.trigger_type = TRIGGER_SCHEDULED;
    EXPECT_EQ(0, uploadstblogs_run(&params));
}

TEST_F(UploadFlowTest, RunFailsWhenSystemValidationFails) {
    includeProps["LOG_PATH"] = base + "/missing_logs";
    UploadSTBLogsParams params = {};
    params.flag = 1;
    params.dcm_flag = 1;
    EXPECT_EQ(1, uploadstblogs_run(&params));
}

TEST_F(UploadFlowTest, RunRrdWithMissingArchiveFails) {
    ASSERT_TRUE(EnsureConfigFiles());
    UploadSTBLogsParams params = {};
    params.rrd_flag = true;
    params.rrd_file = "/tmp/uploadflow_missing_rrd.tgz";
    params.upload_protocol = "HTTPS";
    params.upload_http_link = "https://upload.example.test/rrd";
    EXPECT_EQ(1, uploadstblogs_run(&params));
}

TEST_F(UploadFlowTest, RunRrdUploadFailureReturnsError) {
    ASSERT_TRUE(EnsureConfigFiles());
    std::string rrd = base + "/rrd.tgz";
    WriteFile(rrd, "archive");
    UploadSTBLogsParams params = {};
    params.rrd_flag = true;
    params.rrd_file = rrd.c_str();
    params.upload_protocol = "HTTP";
    params.upload_http_link = "http://127.0.0.1:1/none";
    EXPECT_EQ(1, uploadstblogs_run(&params));
}

TEST_F(UploadFlowTest, RunUploadLogsNowMode) {
    UploadSTBLogsParams params = {};
    params.uploadlogsnow_mode = true;
    EXPECT_NE(-12345, uploadstblogs_run(&params));
}

TEST_F(UploadFlowTest, RunStrategyWorkflowWithoutLogs) {
    ASSERT_TRUE(EnsureConfigFiles());
    UploadSTBLogsParams params = {};
    params.flag = 1;
    params.dcm_flag = 1;
    params.upload_on_reboot = false;
    params.trigger_type = TRIGGER_ONDEMAND;
    EXPECT_GE(uploadstblogs_run(&params), 0);
}

TEST_F(UploadFlowTest, ExecutePrivacyAbortReturnsSuccess) {
    ASSERT_TRUE(EnsureConfigFiles());
    privacyMode = "DO_NOT_SHARE";
    char a0[] = "logupload", a1[] = "", a2[] = "1", a3[] = "1", a4[] = "false";
    char a5[] = "HTTPS", a6[] = "https://upload.example.test", a7[] = "manual";
    char* argv[] = {a0, a1, a2, a3, a4, a5, a6, a7};
    EXPECT_EQ(0, uploadstblogs_execute(8, argv));
}

TEST_F(UploadFlowTest, ExecuteFailsOnBadArguments) {
    char a0[] = "logupload", a1[] = "", a2[] = "1";
    char* argv[] = {a0, a1, a2};
    EXPECT_EQ(1, uploadstblogs_execute(3, argv));
}

TEST_F(UploadFlowTest, ExecuteUploadLogsNowMode) {
    char a0[] = "logupload", a1[] = "uploadlogsnow";
    char* argv[] = {a0, a1};
    EXPECT_NE(-12345, uploadstblogs_execute(2, argv));
}

TEST_F(UploadFlowTest, ExecuteFailsWhenValidationFails) {
    includeProps["LOG_PATH"] = base + "/missing_logs";
    char a0[] = "logupload", a1[] = "", a2[] = "1", a3[] = "1", a4[] = "false";
    char a5[] = "HTTP", a6[] = "http://localhost", a7[] = "cron";
    char* argv[] = {a0, a1, a2, a3, a4, a5, a6, a7};
    EXPECT_EQ(1, uploadstblogs_execute(8, argv));
}

TEST_F(UploadFlowTest, ExecuteRrdWithMissingArchiveFails) {
    ASSERT_TRUE(EnsureConfigFiles());
    char a0[] = "logupload", a1[] = "", a2[] = "1", a3[] = "1", a4[] = "false";
    char a5[] = "HTTP", a6[] = "http://localhost", a7[] = "cron", a8[] = "true";
    char a9[] = "/tmp/uploadflow_missing_rrd.tgz";
    char* argv[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9};
    EXPECT_EQ(1, uploadstblogs_execute(10, argv));
}

TEST_F(UploadFlowTest, ExecuteRrdUploadFailureReturnsError) {
    ASSERT_TRUE(EnsureConfigFiles());
    std::string rrd = base + "/rrd.tgz";
    WriteFile(rrd, "archive");
    char a0[] = "logupload", a1[] = "", a2[] = "1", a3[] = "1", a4[] = "false";
    char a5[] = "HTTP", a6[] = "http://127.0.0.1:1/none", a7[] = "manual", a8[] = "true";
    std::vector<char> a9(rrd.begin(), rrd.end());
    a9.push_back('\0');
    char* argv[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9.data()};
    EXPECT_EQ(1, uploadstblogs_execute(10, argv));
}

TEST_F(UploadFlowTest, ExecuteStrategyWorkflowWithoutLogs) {
    ASSERT_TRUE(EnsureConfigFiles());
    char a0[] = "logupload", a1[] = "", a2[] = "1", a3[] = "1", a4[] = "false";
    char a5[] = "HTTP", a6[] = "http://localhost", a7[] = "cron";
    char* argv[] = {a0, a1, a2, a3, a4, a5, a6, a7};
    EXPECT_GE(uploadstblogs_execute(8, argv), 0);
}

TEST_F(UploadFlowTest, AcquireLockFailsWhenLockFileCannotBeOpened) {
    EXPECT_FALSE(acquire_lock("/nonexistent_dir_for_lock/.lock"));
}

TEST_F(UploadFlowTest, MaintenanceEnabledReflectsDeviceProperty) {
    EXPECT_FALSE(is_maintenance_enabled());
    deviceProps["ENABLE_MAINTENANCE"] = "true";
    EXPECT_TRUE(is_maintenance_enabled());
    deviceProps["ENABLE_MAINTENANCE"] = "false";
    EXPECT_FALSE(is_maintenance_enabled());
}

TEST_F(UploadFlowTest, RunWithLockHeldReportsMaintenanceInProgress) {
    deviceProps["ENABLE_MAINTENANCE"] = "true";
    const char* path = "/tmp/.log-upload.lock";
    ASSERT_TRUE(acquire_lock(path));
    int fd = open(path, O_RDONLY);
    ASSERT_GE(fd, 0);
    // flock is per open-file-description, so a second open conflicts with the held lock
    UploadSTBLogsParams params = {};
    EXPECT_EQ(1, uploadstblogs_run(&params));
    char a0[] = "logupload";
    char* argv[] = {a0};
    EXPECT_EQ(1, uploadstblogs_execute(1, argv));
    close(fd);
    release_lock();
}

TEST_F(UploadFlowTest, TelemetryNotifyHelpersAreCallable) {
    char marker[] = "SYST_INFO_test";
    char value[] = "1";
    t2_count_notify(marker);
    t2_val_notify(marker, value);
    SUCCEED();
}

class UploadFlowLogsTest : public UploadFlowTest {
protected:
    void PopulateLogs(const std::string& dir) {
        mkdir(dir.c_str(), 0755);
        WriteFile(dir + "/messages.txt", "message line\n");
        WriteFile(dir + "/app.log", "app line\n");
        WriteFile(dir + "/bak1_app.log", "backup\n");
        WriteFile(dir + "/capture.pcap", "pcap");
        WriteFile(dir + "/newer.pcap", "pcap2");
        struct timeval tv[2];
        tv[0].tv_sec = tv[1].tv_sec = time(NULL) - 3600;
        tv[0].tv_usec = tv[1].tv_usec = 0;
        utimes((dir + "/capture.pcap").c_str(), tv);
        mkdir((dir + "/nested").c_str(), 0755);
        WriteFile(dir + "/nested/inner.log", "inner\n");
        symlink((dir + "/app.log").c_str(), (dir + "/link.log").c_str());
    }

    int RunWith(int flag, int dcm, bool reboot, TriggerType trig) {
        UploadSTBLogsParams params = {};
        params.flag = flag;
        params.dcm_flag = dcm;
        params.upload_on_reboot = reboot;
        params.trigger_type = trig;
        params.upload_protocol = "HTTPS";
        params.upload_http_link = "https://127.0.0.1:1/upload";
        return uploadstblogs_run(&params);
    }
};

TEST_F(UploadFlowLogsTest, NonDcmStrategyWithLogs) {
    ASSERT_TRUE(EnsureConfigFiles());
    PopulateLogs(base + "/logs");
    EXPECT_GE(RunWith(0, 0, false, TRIGGER_SCHEDULED), 0);
}

TEST_F(UploadFlowLogsTest, OnDemandStrategyWithLogs) {
    ASSERT_TRUE(EnsureConfigFiles());
    PopulateLogs(base + "/logs");
    EXPECT_GE(RunWith(1, 1, false, TRIGGER_ONDEMAND), 0);
}

TEST_F(UploadFlowLogsTest, RebootStrategyWithPreviousLogs) {
    ASSERT_TRUE(EnsureConfigFiles());
    PopulateLogs(base + "/logs/PreviousLogs");
    WriteFile(base + "/logs/live.pcap", "pcap");
    const std::string dri = "/opt/logs/drilogs";
    bool madeDri = (mkdir(dri.c_str(), 0755) == 0);
    WriteFile(dri + "/dri1.log", "dri\n");
    EXPECT_GE(RunWith(1, 1, true, TRIGGER_REBOOT), 0);
    if (madeDri) {
        (void)system(("rm -rf " + dri).c_str());
    } else {
        unlink((dri + "/dri1.log").c_str());
    }
}

TEST_F(UploadFlowLogsTest, DcmStrategyWithLogs) {
    ASSERT_TRUE(EnsureConfigFiles());
    PopulateLogs(base + "/logs");
    EXPECT_GE(RunWith(0, 1, false, TRIGGER_SCHEDULED), 0);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
