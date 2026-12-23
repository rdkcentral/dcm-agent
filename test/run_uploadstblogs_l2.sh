#!/bin/sh
####################################################################################
# If not stated otherwise in this file or this component's LICENSE file the
# following copyright and licenses apply:
#
# Copyright 2024 RDK Management
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
####################################################################################

# Test runner for uploadSTBLogs L2 tests

export top_srcdir=`pwd`
RESULT_DIR="/tmp/l2_test_report"
TEST_DIR="functional-tests/tests"

# Test helpers stop processes with SIGTERM instead of SIGKILL so gcov data is flushed
export DCM_COVERAGE_MODE=1

# Create result directory
mkdir -p "$RESULT_DIR"

# Setup debug logging
echo "LOG.RDK.DEFAULT" >> /etc/debug.ini

# Ensure properties files exist
touch /etc/device.properties /etc/include.properties

if command -v ldconfig >/dev/null 2>&1; then
    ldconfig
fi

if grep -q '^RDK_PROFILE=' /etc/device.properties; then
  sed -i 's/^RDK_PROFILE=.*/RDK_PROFILE=TV/' /etc/device.properties
else
  echo 'RDK_PROFILE=TV' >> /etc/device.properties
fi

if grep -q '^LOG_PATH=' /etc/include.properties; then
    sed -i 's#^LOG_PATH=.*#LOG_PATH=/opt/logs/#' /etc/include.properties
else
    echo "LOG_PATH=/opt/logs/" >> /etc/include.properties
fi

if grep -q '^PERSISTENT_PATH=' /etc/include.properties; then
    sed -i 's#^PERSISTENT_PATH=.*#PERSISTENT_PATH=/opt/#' /etc/include.properties
else
    echo "PERSISTENT_PATH=/opt/" >> /etc/include.properties
fi

# Ensure device properties exist
if [ ! -f /etc/device.properties ]; then
    touch /etc/device.properties
fi

if ! grep -q "DEVICE_TYPE=" /etc/device.properties; then
    echo "DEVICE_TYPE=mediaclient" >> /etc/device.properties
fi

if ! grep -q "BUILD_TYPE=" /etc/device.properties; then
    echo "BUILD_TYPE=dev" >> /etc/device.properties
fi

echo "AA:BB:CC:dd:EE:FF" >> /tmp/.estb_mac

cd /usr/common_utilities
sed -i '/file_upload\.sslverify/s/= 1;/= 0;/' uploadutils/mtls_upload.c
sed -i 's/\(ret_code = setCommonCurlOpt(curl, s3url, NULL, \)true\()\)/\1false\2/g' uploadutils/uploadUtil.c
sed -i '/if (auth) {/,/}/s/^/\/\/ /' uploadutils/uploadUtil.c
cd -

echo pwd

# Create log directories
mkdir -p /opt/logs
mkdir -p /opt/logs/PreviousLogs
touch /opt/logs/PreviousLogs/logupload.log

# Baseline is normally created by run_l2.sh; create it here only when run standalone
sh "$top_srcdir/test/l2_coverage.sh" ensure

echo "====================================="
echo "Running uploadSTBLogs L2 Test Suite"
echo "====================================="

# Run test suites

echo ""
echo "1. Running usbLogupload Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/usb_logupload.json test/functional-tests/tests/test_usb_logupload.py

echo ""
echo "2. Running UploadLogsNow Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/uploadLogsNow.json test/functional-tests/tests/test_uploadLogsNow.py

echo ""
echo "3. Running Error Handling Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/error_handling.json test/functional-tests/tests/test_uploadstblogs_error_handling.py


mkdir -p /opt/logs
mkdir -p /opt/logs/PreviousLogs

echo ""
echo "4. Running Normal Upload Tests..."
mkdir -p /opt/logs/PreviousLogs
pytest -v --json-report --json-report-summary \
        --json-report-file $RESULT_DIR/upload_normal.json test/functional-tests/tests/test_uploadstblogs_normal_upload.py


echo ""
echo "5. Running Retry Logic Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/retry_logic.json test/functional-tests/tests/test_uploadstblogs_retry_logic.py

echo ""
echo "6. Running Security Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/security.json test/functional-tests/tests/test_uploadstblogs_security.py

echo ""
echo "7. Running Resource Management Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/resource_management.json test/functional-tests/tests/test_uploadstblogs_resource_management.py

echo ""
echo "8. Running Upload Strategy Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/upload_strategies.json test/functional-tests/tests/test_uploadstblogs_upload_strategies.py

echo ""
echo "10. Running Sync Gate - backup_logs Sentinel Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/sync_gate_backup_logs.json test/functional-tests/tests/test_uploadstblogs_sync_gate_backup_logs.py

echo ""
echo "11. Running Sync Gate - NTP Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/sync_gate_ntp.json test/functional-tests/tests/test_uploadstblogs_sync_gate_ntp.py

echo ""
echo "12. Running Sync Gate - Reboot Reason Sentinel Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/sync_gate_reboot_reason.json test/functional-tests/tests/test_uploadstblogs_sync_gate_reboot_reason.py

echo ""
echo "13. Running Sync Gate - Telemetry Prevlogs Sentinel Tests..."
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/sync_gate_telemetry_prevlogs.json test/functional-tests/tests/test_uploadstblogs_sync_gate_telemetry_prevlogs.py

# Sync-gate suites remove PreviousLogs; restore it and clear any stale lock
prepare_env() {
    mkdir -p /opt/logs/PreviousLogs
    rm -f /tmp/.log-upload.lock
}

echo ""
echo "14. Running DCM Strategy Tests..."
prepare_env
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/dcm_strategy.json test/functional-tests/tests/test_uploadstblogs_dcm_strategy.py

echo ""
echo "15. Running On-Demand Strategy Tests..."
prepare_env
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/ondemand_strategy.json test/functional-tests/tests/test_uploadstblogs_ondemand_strategy.py

echo ""
echo "16. Running RRD Strategy Tests..."
prepare_env
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/rrd_strategy.json test/functional-tests/tests/test_uploadstblogs_rrd_strategy.py

echo ""
echo "17. Running HTTP Error Handling Tests..."
prepare_env
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/http_errors.json test/functional-tests/tests/test_uploadstblogs_http_errors.py

echo ""
echo "18. Running CodeBig Fallback Tests..."
prepare_env
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/codebig_fallback.json test/functional-tests/tests/test_uploadstblogs_codebig_fallback.py

echo ""
echo "19. Running Privacy Abort Tests..."
prepare_env
pytest -v --json-report --json-report-summary \
    --json-report-file $RESULT_DIR/privacy_abort.json test/functional-tests/tests/test_uploadstblogs_privacy_abort.py

echo ""
echo "20. Running uploadSTBLogs Unit Tests..."
gtest_fail=0
for gtest in "$top_srcdir"/uploadstblogs/unittest/*_gtest; do
    if [ -x "$gtest" ]; then
        "$gtest" --gtest_brief=1 || gtest_fail=1
    fi
done
if [ "$gtest_fail" -ne 0 ]; then
    echo "One or more uploadSTBLogs unit tests failed" >&2
fi

echo ""
echo "====================================="
echo "Test Execution Complete"
echo "====================================="
echo "Results saved to: $RESULT_DIR"
echo ""

# Capture, filter and report L2 coverage (cumulative with run_l2.sh data)
sh "$top_srcdir/test/l2_coverage.sh" report

# Report the component-specific result; repository-wide coverage is diluted by
# dcm, backup_logs, and usbLogUpload sources not targeted by this runner.
lcov --extract /tmp/l2_coverage/coverage.info \
    "$top_srcdir/uploadstblogs/src/*.c" \
    --output-file /tmp/l2_coverage/uploadstblogs.info \
    --rc lcov_branch_coverage=1
lcov --summary /tmp/l2_coverage/uploadstblogs.info \
    --rc lcov_branch_coverage=1
