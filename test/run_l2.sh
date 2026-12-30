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

export top_srcdir=`pwd`
RESULT_DIR="/tmp/l2_test_report"
LOCAL_DIR="/usr/local"
RBUS_INSTALL_DIR="/usr/local"

# Test helpers stop daemons with SIGTERM instead of SIGKILL so gcov data is flushed
export DCM_COVERAGE_MODE=1

mkdir -p "$RESULT_DIR"
echo "LOG.RDK.DEFAULT" >> /etc/debug.ini

if ! grep -q "LOG_PATH=/opt/logs/" /etc/include.properties; then
    echo "LOG_PATH=/opt/logs/" >> /etc/include.properties
fi

if ! grep -q "PERSISTENT_PATH=/opt/" /etc/include.properties; then
    echo "PERSISTENT_PATH=/opt/" >> /etc/include.properties
fi

# lcov baseline: zero counters before any test runs
sh "$top_srcdir/test/l2_coverage.sh" init

pytest -v --json-report --json-report-summary --json-report-file $RESULT_DIR/run_dcm-agent.json test/functional-tests/tests/test_start_dcm-agent.py

pytest -v --json-report --json-report-summary --json-report-file $RESULT_DIR/bootup_sequence.json test/functional-tests/tests/test_bootup_sequence.py

pytest -v --json-report --json-report-summary --json-report-file $RESULT_DIR/file_existence.json test/functional-tests/tests/test_existence_of_dcmsettingsFile.py

pytest -v --json-report --json-report-summary --json-report-file $RESULT_DIR/log_upload_reboot_true_test.json test/functional-tests/tests/test_log_upload_onreboot_true_case.py

pytest -v --json-report --json-report-summary --json-report-file $RESULT_DIR/log_upload_reboot_false_test.json test/functional-tests/tests/test_log_upload_onreboot_false_case.py

if ! grep -q "ENABLE_MAINTENANCE=" /etc/device.properties; then
    echo "ENABLE_MAINTENANCE=true" >> /etc/device.properties
fi

pytest -v --json-report --json-report-summary --json-report-file $RESULT_DIR/log_upload_reboot_MM_test.json test/functional-tests/tests/test_log_upload_onreboot_MM_case.py
test_status=$?

# Flush daemon counters before the final capture.
dcmd_pid=$(pidof dcmd 2>/dev/null || true)
if [ -n "$dcmd_pid" ]; then
    kill -TERM "$dcmd_pid"
    attempts=0
    while kill -0 "$dcmd_pid" 2>/dev/null && [ "$attempts" -lt 50 ]; do
        sleep 0.1
        attempts=$((attempts + 1))
    done
    if kill -0 "$dcmd_pid" 2>/dev/null; then
        echo "dcmd did not exit after SIGTERM" >&2
        exit 1
    fi
fi

pytest -v --json-report --json-report-summary \
    --json-report-file "$RESULT_DIR/backup_logs.json" \
    test/functional-tests/tests/test_backup_engine.py \
    test/functional-tests/tests/test_backuplog_config_manager.py \
    test/functional-tests/tests/test_backuplogs_special_files.py \
    test/functional-tests/tests/test_backuplogs_system_integration.py || test_status=1

# Capture, filter and report L2 coverage
sh "$top_srcdir/test/l2_coverage.sh" report
coverage_status=$?

if [ "$test_status" -ne 0 ]; then
    exit "$test_status"
fi
exit "$coverage_status"
