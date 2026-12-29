# DCM Agent L2 Coverage Report

**Generated:** 2026-12-22  
**Component:** `DCM Agent` (`.`)  
**Test suite:** `test/functional-tests/tests`  
**Coverage tool:** lcov (source-level instrumentation via `--coverage`)

---

## 1. Executive Summary

**L2 Test Coverage**

| Metric | Value |
|---|:---:|
| Source functions found (lcov) | 253 |
| Functions hit (lcov) | 156 |
| Functions not hit (lcov) | 97 |
| Current functional coverage (lcov) | 61.7% |
| Target L2 functional coverage | ~100% |

> Function counts and hits use lcov FNF/FNH records from matched source files.
> Source discovery includes C and C++ files under `./**/*.{c,cc,cpp,cxx}`; coverage is limited to files recorded by lcov.

**L2 Test Summary**

| Metric | Value |
|---|:---:|
| Feature files | 22 |
| Feature scenarios | 98 |
| Pytest files | 23 |
| Test functions (`test_*`) | 168 |
| Mapped feature/test pairs | 10 / 22 |
| Unmatched test files | 13 |
| Line coverage (lcov) | 39.8% (2220 of 5581 lines) |

> Function totals are read from lcov rather than inferred from a source-code heuristic.
> Disabled test functions (skip markers or commented definitions): 0;
> files with no enabled test functions: 0.
> Test counts include skipped definitions and are not pass/fail results. Skip counts are
> estimates; conditional, class-level and module-level skips are not evaluated.

---

## 2. Feature ↔ Test Mapping

### 2.1 Mapped Pairs

| # | Feature File | Scenarios | Test File | Tests | Status |
|:---:|---|:---:|---|:---:|:---:|
| 1 | `uploadstblogs_error_handling.feature` | 2 | `test_uploadstblogs_error_handling.py` | 14 | PASS |
| 2 | `uploadstblogs_normal_upload.feature` | 2 | `test_uploadstblogs_normal_upload.py` | 2 | PASS |
| 3 | `uploadstblogs_resource_management.feature` | 3 | `test_uploadstblogs_resource_management.py` | 12 | PASS |
| 4 | `uploadstblogs_retry_logic.feature` | 3 | `test_uploadstblogs_retry_logic.py` | 11 | PASS |
| 5 | `uploadstblogs_security.feature` | 4 | `test_uploadstblogs_security.py` | 11 | PASS |
| 6 | `uploadstblogs_sync_gate_ntp.feature` | 6 | `test_uploadstblogs_sync_gate_ntp.py` | 6 | PASS |
| 7 | `uploadstblogs_sync_gate_reboot_reason.feature` | 5 | `test_uploadstblogs_sync_gate_reboot_reason.py` | 5 | PASS |
| 8 | `uploadstblogs_sync_gate_telemetry_prevlogs.feature` | 5 | `test_uploadstblogs_sync_gate_telemetry_prevlogs.py` | 5 | PASS |
| 9 | `uploadstblogs_sync_gates.feature` | 13 | `test_uploadstblogs_sync_gates.py` | 1 | **GAP** (12 missing) |
| 10 | `uploadstblogs_upload_strategies.feature` | 3 | `test_uploadstblogs_upload_strategies.py` | 16 | PASS |
| | **Totals** | **46** | | **83** | |

> PASS means the test-definition count meets the scenario count, not that tests passed.
> Matching uses the same relative directory and feature stem, with an optional
> test_ prefix and explicit aliases for renamed test modules. Scenario Outline rows
> and parametrized cases are not expanded.

### 2.2 Tests Exceeding Scenario Count

> Extra functions can include setup/teardown split more granularly than feature scenarios.

| Feature File | Scenarios | Test File | Tests | Extra |
|---|:---:|---|:---:|:---:|
| `uploadstblogs_error_handling.feature` | 2 | `test_uploadstblogs_error_handling.py` | 14 | +12 |
| `uploadstblogs_resource_management.feature` | 3 | `test_uploadstblogs_resource_management.py` | 12 | +9 |
| `uploadstblogs_retry_logic.feature` | 3 | `test_uploadstblogs_retry_logic.py` | 11 | +8 |
| `uploadstblogs_security.feature` | 4 | `test_uploadstblogs_security.py` | 11 | +7 |
| `uploadstblogs_upload_strategies.feature` | 3 | `test_uploadstblogs_upload_strategies.py` | 16 | +13 |

### 2.3 Orphan Tests (test exists, no feature file)

| Test File | Tests | Note |
|---|:---:|---|
| `test_backup_engine.py` | 15 | **Missing `.feature` file** |
| `test_backuplog_config_manager.py` | 11 | **Missing `.feature` file** |
| `test_backuplogs_special_files.py` | 13 | **Missing `.feature` file** |
| `test_backuplogs_system_integration.py` | 11 | **Missing `.feature` file** |
| `test_bootup_sequence.py` | 7 | **Missing `.feature` file** |
| `test_existence_of_dcmsettingsFile.py` | 2 | **Missing `.feature` file** |
| `test_log_upload_onreboot_MM_case.py` | 3 | **Missing `.feature` file** |
| `test_log_upload_onreboot_false_case.py` | 2 | **Missing `.feature` file** |
| `test_log_upload_onreboot_true_case.py` | 2 | **Missing `.feature` file** |
| `test_start_dcm-agent.py` | 5 | **Missing `.feature` file** |
| `test_uploadLogsNow.py` | 4 | **Missing `.feature` file** |
| `test_uploadstblogs_sync_gate_backup_logs.py` | 3 | **Missing `.feature` file** |
| `test_usb_logupload.py` | 7 | **Missing `.feature` file** |

### 2.4 Orphan Features (feature exists, no test file)

| Feature File | Scenarios | Note |
|---|:---:|---|
| `backup_logs_config_manager.feature` | 9 | **Missing test file** |
| `backup_logs_engine.feature` | 10 | **Missing test file** |
| `backup_logs_special_files.feature` | 9 | **Missing test file** |
| `backup_logs_sys_integration.feature` | 10 | **Missing test file** |
| `dcm-agent_bootup_sequence.feature` | 1 | **Missing test file** |
| `dcm-agent_check_file_existence.feature` | 1 | **Missing test file** |
| `dcm-agent_cron_NULL_check.feature` | 1 | **Missing test file** |
| `dcm-agent_logupload_Uploadonreboot_MMenabled.feature` | 1 | **Missing test file** |
| `dcm-agent_logupload_Uploadonreboot_false.feature` | 1 | **Missing test file** |
| `dcm-agent_logupload_Uploadonreboot_true.feature` | 1 | **Missing test file** |
| `dcm-agent_start.feature` | 1 | **Missing test file** |
| `usblogupload.feature` | 7 | **Missing test file** |

---

## 3. Source Module Coverage (lcov)

| Module | Lines | Functions | Coverage Bar |
|---|:---:|:---:|---|
| `backup_logs/src/backup_engine.c` | 0.0% (0/256) | 0.0% (0/5) | `░░░░░░░░░░░░░░░░░░░░` |
| `backup_logs/src/backup_logs.c` | 0.0% (0/142) | 0.0% (0/6) | `░░░░░░░░░░░░░░░░░░░░` |
| `backup_logs/src/config_manager.c` | 0.0% (0/40) | 0.0% (0/1) | `░░░░░░░░░░░░░░░░░░░░` |
| `backup_logs/src/special_files.c` | 0.0% (0/131) | 0.0% (0/6) | `░░░░░░░░░░░░░░░░░░░░` |
| `backup_logs/src/sys_integration.c` | 0.0% (0/16) | 0.0% (0/1) | `░░░░░░░░░░░░░░░░░░░░` |
| `backup_logs/unittest/backup_engine_gtest.cpp` | — | — | no data |
| `backup_logs/unittest/backup_logs_gtest.cpp` | — | — | no data |
| `backup_logs/unittest/config_manager_gtest.cpp` | — | — | no data |
| `backup_logs/unittest/special_files_gtest.cpp` | — | — | no data |
| `backup_logs/unittest/sys_integration_gtest.cpp` | — | — | no data |
| `dcm.c` | 75.9% (145/191) | 100.0% (5/5) | `███████████████░░░░░` |
| `dcm_cronparse.c` | 69.6% (378/543) | 100.0% (28/28) | `██████████████░░░░░░` |
| `dcm_parseconf.c` | 72.3% (297/411) | 100.0% (15/15) | `██████████████░░░░░░` |
| `dcm_rbus.c` | 63.0% (145/230) | 100.0% (13/13) | `█████████████░░░░░░░` |
| `dcm_schedjob.c` | 72.5% (95/131) | 100.0% (7/7) | `███████████████░░░░░` |
| `dcm_utils.c` | 78.4% (76/97) | 100.0% (8/8) | `████████████████░░░░` |
| `docker-device-mgt-service-test/native-platform/mock-rfc-providers/rfc_provider.c` | — | — | no data |
| `unittest/dcm_cronparse_gtest.cpp` | — | — | no data |
| `unittest/dcm_gtest.cpp` | — | — | no data |
| `unittest/dcm_parseconf_gtest.cpp` | — | — | no data |
| `unittest/dcm_rbus_gtest.cpp` | — | — | no data |
| `unittest/dcm_schedjob_gtest.cpp` | — | — | no data |
| `unittest/dcm_utils_gtest.cpp` | — | — | no data |
| `unittest/mocks/mockrbus.cpp` | — | — | no data |
| `uploadstblogs/src/archive_manager.c` | 34.5% (117/339) | 52.9% (9/17) | `███████░░░░░░░░░░░░░` |
| `uploadstblogs/src/cleanup_handler.c` | 10.3% (22/214) | 10.0% (1/10) | `██░░░░░░░░░░░░░░░░░░` |
| `uploadstblogs/src/context_manager.c` | 64.0% (144/225) | 85.7% (6/7) | `█████████████░░░░░░░` |
| `uploadstblogs/src/event_manager.c` | 24.0% (35/146) | 33.3% (5/15) | `█████░░░░░░░░░░░░░░░` |
| `uploadstblogs/src/file_operations.c` | 23.2% (93/400) | 36.8% (7/19) | `█████░░░░░░░░░░░░░░░` |
| `uploadstblogs/src/md5_utils.c` | 19.8% (18/91) | 33.3% (1/3) | `████░░░░░░░░░░░░░░░░` |
| `uploadstblogs/src/path_handler.c` | 27.2% (62/228) | 60.0% (3/5) | `█████░░░░░░░░░░░░░░░` |
| `uploadstblogs/src/rbus_interface.c` | 48.1% (37/77) | 60.0% (3/5) | `██████████░░░░░░░░░░` |
| `uploadstblogs/src/retry_logic.c` | 25.8% (17/66) | 66.7% (2/3) | `█████░░░░░░░░░░░░░░░` |
| `uploadstblogs/src/strategies.c` | 2.7% (17/622) | 8.3% (2/24) | `█░░░░░░░░░░░░░░░░░░░` |
| `uploadstblogs/src/strategy_handler.c` | 50.0% (30/60) | 100.0% (2/2) | `██████████░░░░░░░░░░` |
| `uploadstblogs/src/strategy_selector.c` | 53.2% (42/79) | 75.0% (3/4) | `███████████░░░░░░░░░` |
| `uploadstblogs/src/upload_engine.c` | 21.6% (19/88) | 50.0% (3/6) | `████░░░░░░░░░░░░░░░░` |
| `uploadstblogs/src/uploadlogsnow.c` | 66.7% (84/126) | 100.0% (4/4) | `█████████████░░░░░░░` |
| `uploadstblogs/src/uploadstblogs.c` | 46.2% (103/223) | 80.0% (8/10) | `█████████░░░░░░░░░░░` |
| `uploadstblogs/src/validation.c` | 73.1% (57/78) | 100.0% (4/4) | `███████████████░░░░░` |
| `uploadstblogs/src/verification.c` | 44.0% (11/25) | 40.0% (2/5) | `█████████░░░░░░░░░░░` |
| `uploadstblogs/unittest/archive_manager_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/cleanup_handler_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/context_manager_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/event_manager_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/file_operations_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/log_collector_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/md5_utils_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/mocks/mock_curl.cpp` | — | — | no data |
| `uploadstblogs/unittest/mocks/mock_file_operations.cpp` | — | — | no data |
| `uploadstblogs/unittest/mocks/mock_rbus.cpp` | — | — | no data |
| `uploadstblogs/unittest/mocks/mock_rdk_utils.cpp` | — | — | no data |
| `uploadstblogs/unittest/path_handler_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/rbus_interface_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/retry_logic_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/strategies_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/strategy_handler_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/strategy_selector_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/upload_engine_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/uploadlogsnow_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/uploadstblogs_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/validation_gtest.cpp` | — | — | no data |
| `uploadstblogs/unittest/verification_gtest.cpp` | — | — | no data |
| `usbLogUpload/src/usb_log_archive.c` | 54.8% (17/31) | 100.0% (1/1) | `███████████░░░░░░░░░` |
| `usbLogUpload/src/usb_log_file_manager.c` | 62.2% (46/74) | 100.0% (4/4) | `████████████░░░░░░░░` |
| `usbLogUpload/src/usb_log_main.c` | 75.0% (51/68) | 100.0% (2/2) | `███████████████░░░░░` |
| `usbLogUpload/src/usb_log_utils.c` | 40.6% (43/106) | 100.0% (5/5) | `████████░░░░░░░░░░░░` |
| `usbLogUpload/src/usb_log_validation.c` | 70.4% (19/27) | 100.0% (3/3) | `██████████████░░░░░░` |
| `usbLogUpload/unittest/usb_log_archive_gtest.cpp` | — | — | no data |
| `usbLogUpload/unittest/usb_log_file_manager_gtest.cpp` | — | — | no data |
| `usbLogUpload/unittest/usb_log_main_gtest.cpp` | — | — | no data |
| `usbLogUpload/unittest/usb_log_utils_gtest.cpp` | — | — | no data |
| `usbLogUpload/unittest/usb_log_validation_gtest.cpp` | — | — | no data |

> Only trace records matched to source files in this module contribute to line coverage.
> Ambiguous source paths are excluded; keep source-relative paths in the tracefile.

---

## 4. Per-Behavior Coverage Detail

> Module-supplied assessment; not inferred from lcov or test counts.

No module-specific behavior assessment supplied.

---

## 5. Scenario-to-Test Gap Analysis

| Feature File | Scenarios | Tests | Missing |
|---|:---:|:---:|:---:|
| `uploadstblogs_sync_gates.feature` | 13 | 1 | **12** |

**Orphan tests** (no feature file):

- `test_backup_engine.py`
- `test_backuplog_config_manager.py`
- `test_backuplogs_special_files.py`
- `test_backuplogs_system_integration.py`
- `test_bootup_sequence.py`
- `test_existence_of_dcmsettingsFile.py`
- `test_log_upload_onreboot_MM_case.py`
- `test_log_upload_onreboot_false_case.py`
- `test_log_upload_onreboot_true_case.py`
- `test_start_dcm-agent.py`
- `test_uploadLogsNow.py`
- `test_uploadstblogs_sync_gate_backup_logs.py`
- `test_usb_logupload.py`

> Unmatched features are listed in section 2.4; counts alone do not prove behavior coverage.

---

## 6. Gap Recommendations

> Module-supplied recommendations; review when the implementation or tests change.

No module-specific recommendations supplied.

---

## 7. Test Infrastructure Notes

No module-specific infrastructure notes supplied.

---

## 8. Appendix: File Inventory

### Feature Files

| # | File | Scenarios |
|:---:|---|:---:|
| 1 | `backup_logs_config_manager.feature` | 9 |
| 2 | `backup_logs_engine.feature` | 10 |
| 3 | `backup_logs_special_files.feature` | 9 |
| 4 | `backup_logs_sys_integration.feature` | 10 |
| 5 | `dcm-agent_bootup_sequence.feature` | 1 |
| 6 | `dcm-agent_check_file_existence.feature` | 1 |
| 7 | `dcm-agent_cron_NULL_check.feature` | 1 |
| 8 | `dcm-agent_logupload_Uploadonreboot_MMenabled.feature` | 1 |
| 9 | `dcm-agent_logupload_Uploadonreboot_false.feature` | 1 |
| 10 | `dcm-agent_logupload_Uploadonreboot_true.feature` | 1 |
| 11 | `dcm-agent_start.feature` | 1 |
| 12 | `uploadstblogs_error_handling.feature` | 2 |
| 13 | `uploadstblogs_normal_upload.feature` | 2 |
| 14 | `uploadstblogs_resource_management.feature` | 3 |
| 15 | `uploadstblogs_retry_logic.feature` | 3 |
| 16 | `uploadstblogs_security.feature` | 4 |
| 17 | `uploadstblogs_sync_gate_ntp.feature` | 6 |
| 18 | `uploadstblogs_sync_gate_reboot_reason.feature` | 5 |
| 19 | `uploadstblogs_sync_gate_telemetry_prevlogs.feature` | 5 |
| 20 | `uploadstblogs_sync_gates.feature` | 13 |
| 21 | `uploadstblogs_upload_strategies.feature` | 3 |
| 22 | `usblogupload.feature` | 7 |
| | **Total** | **98** |

### Test Files

| # | File | Tests |
|:---:|---|:---:|
| 1 | `test_backup_engine.py` | 15 |
| 2 | `test_backuplog_config_manager.py` | 11 |
| 3 | `test_backuplogs_special_files.py` | 13 |
| 4 | `test_backuplogs_system_integration.py` | 11 |
| 5 | `test_bootup_sequence.py` | 7 |
| 6 | `test_existence_of_dcmsettingsFile.py` | 2 |
| 7 | `test_log_upload_onreboot_MM_case.py` | 3 |
| 8 | `test_log_upload_onreboot_false_case.py` | 2 |
| 9 | `test_log_upload_onreboot_true_case.py` | 2 |
| 10 | `test_start_dcm-agent.py` | 5 |
| 11 | `test_uploadLogsNow.py` | 4 |
| 12 | `test_uploadstblogs_error_handling.py` | 14 |
| 13 | `test_uploadstblogs_normal_upload.py` | 2 |
| 14 | `test_uploadstblogs_resource_management.py` | 12 |
| 15 | `test_uploadstblogs_retry_logic.py` | 11 |
| 16 | `test_uploadstblogs_security.py` | 11 |
| 17 | `test_uploadstblogs_sync_gate_backup_logs.py` | 3 |
| 18 | `test_uploadstblogs_sync_gate_ntp.py` | 6 |
| 19 | `test_uploadstblogs_sync_gate_reboot_reason.py` | 5 |
| 20 | `test_uploadstblogs_sync_gate_telemetry_prevlogs.py` | 5 |
| 21 | `test_uploadstblogs_sync_gates.py` | 1 |
| 22 | `test_uploadstblogs_upload_strategies.py` | 16 |
| 23 | `test_usb_logupload.py` | 7 |
| | **Total** | **168** |
