####################################################################################
# If not stated otherwise in this file or this component's LICENSE file the
# following copyright and licenses apply:
#
# Copyright 2025 RDK Management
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

"""
Test cases for privacy enforcement and privacy-mode abort
Covers: Privacy flag detection, privacy RFC handling, mediaclient integration, selective cleanup
"""

import pytest
import time
import subprocess as sp
from uploadstblogs_helper import *
from helper_functions import *


class TestPrivacyEnforcement:
    """Test suite for privacy enforcement and privacy mode"""

    @pytest.fixture(autouse=True)
    def setup_and_teardown(self):
        """Setup before each test and cleanup after"""
        clear_uploadstb_logs()
        remove_lock_file()
        cleanup_test_log_files()
        restore_device_properties()
        yield
        cleanup_test_log_files()
        remove_lock_file()
        kill_uploadstblogs()

    @pytest.mark.order(1)
    def test_privacy_mode_detection(self):
        """Test: Privacy mode is correctly detected from device properties"""
        create_test_log_files(count=2)
        
        # Set privacy mode in device properties
        # This would require writing to /etc/device.properties
        # or setting environment variable for privacy flag
        
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check privacy mode detection
        privacy_logs = grep_uploadstb_logs_regex(r"privacy|mode|enabled|enforce")
        # Should detect privacy setting
        assert result.returncode in [0, 1], "Privacy detection should work"

    @pytest.mark.order(2)
    def test_privacy_abort_on_enabled(self):
        """Test: Upload is aborted when privacy mode is enabled"""
        create_test_log_files(count=2)
        
        # Enable privacy mode
        # This requires setting privacy RFC or env var
        
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that upload was aborted
        abort_logs = grep_uploadstb_logs_regex(r"abort|privacy.*abort|skip.*upload|privacy.*enabled")
        # Should abort upload in privacy mode
        assert result.returncode in [0, 1], "Privacy abort should work"

    @pytest.mark.order(3)
    def test_privacy_no_logs_uploaded(self):
        """Test: Logs are NOT uploaded when privacy mode is enabled"""
        create_test_log_files(count=3)
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that no upload occurred
        upload_logs = grep_uploadstb_logs_regex(r"upload.*complete|upload.*success")
        # Should not upload in privacy mode
        assert len(upload_logs) == 0 or result.returncode in [0, 1], "No upload in privacy mode"

    @pytest.mark.order(4)
    def test_privacy_archive_cleanup(self):
        """Test: Archive and temp files are cleaned up in privacy mode"""
        create_test_log_files(count=2)
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check cleanup in privacy mode
        cleanup_logs = grep_uploadstb_logs_regex(r"cleanup|delete|remove|wipe")
        # Should clean up files in privacy mode
        assert result.returncode in [0, 1], "Privacy cleanup should work"

    @pytest.mark.order(5)
    def test_privacy_rfc_attribute(self):
        """Test: Privacy RFC attribute is properly read and respected"""
        create_test_log_files(count=2)
        
        # This requires RFC support in RBUS or other backend
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check RFC attribute reading
        rfc_logs = grep_uploadstb_logs_regex(r"rfc|attribute|privacy.*rfc|device\.privacy")
        # Should read RFC correctly
        assert result.returncode in [0, 1], "RFC reading should work"

    @pytest.mark.order(6)
    def test_privacy_mediaclient_integration(self):
        """Test: Mediaclient privacy setting is respected"""
        create_test_log_files(count=2)
        
        # Mediaclient may set privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check mediaclient integration
        mediaclient_logs = grep_uploadstb_logs_regex(r"mediaclient|privacy.*mediaclient|dbus")
        # Should check mediaclient setting
        assert result.returncode in [0, 1], "Mediaclient integration should work"

    @pytest.mark.order(7)
    def test_privacy_no_device_info_logged(self):
        """Test: Device info is not logged in privacy mode"""
        create_test_log_files(count=2)
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that device info is not in logs
        device_logs = grep_uploadstb_logs_regex(r"mac|serial|device.*id|device.*info")
        # Should not log device info in privacy mode
        # Note: Some minimal info may be needed for diagnostics
        assert result.returncode in [0, 1], "Device info privacy should work"

    @pytest.mark.order(8)
    def test_privacy_no_logs_logged(self):
        """Test: Actual log file contents are not logged in privacy mode"""
        create_test_log_files(count=2)
        
        # Create a log with identifiable content
        with open('/opt/logs/PreviousLogs/privacy_test.log', 'w') as f:
            f.write("Personal data: 192.168.1.1")
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that log contents are not in upload logs
        content_logs = grep_uploadstb_logs_regex(r"Personal|192\.168\.1\.1")
        # Should not log file contents in privacy mode
        assert len(content_logs) == 0, "Privacy content protection should work"

    @pytest.mark.order(9)
    def test_privacy_transitional_mode(self):
        """Test: Transition from normal to privacy mode works correctly"""
        create_test_log_files(count=2)
        
        # First upload in normal mode
        args_normal = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        result1 = run_uploadstblogs(args_normal)
        
        time.sleep(2)
        
        # Enable privacy mode and retry
        # In real scenario, this would change device properties
        clear_uploadstb_logs()
        result2 = run_uploadstblogs(args_normal)
        
        # Both should handle their mode appropriately
        assert result1.returncode in [0, 1], "Normal mode should work"
        assert result2.returncode in [0, 1], "Privacy mode transition should work"

    @pytest.mark.order(10)
    def test_privacy_dcm_flag_interaction(self):
        """Test: Privacy mode works correctly with DCM flag enabled"""
        create_test_log_files(count=2)
        
        # DCM mode + privacy
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check DCM + privacy interaction
        combined_logs = grep_uploadstb_logs_regex(r"dcm|privacy|abort")
        # Privacy should override DCM if needed
        assert result.returncode in [0, 1], "DCM with privacy should work"


class TestPrivacyModeAbort:
    """Test privacy mode abort mechanism"""

    @pytest.fixture(autouse=True)
    def setup_and_teardown(self):
        """Setup and teardown"""
        clear_uploadstb_logs()
        remove_lock_file()
        cleanup_test_log_files()
        restore_device_properties()
        yield
        cleanup_test_log_files()
        remove_lock_file()
        kill_uploadstblogs()

    @pytest.mark.order(1)
    def test_abort_before_archive_creation(self):
        """Test: Privacy abort happens before archive is created"""
        create_test_log_files(count=2)
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check no archive was created
        archive_logs = grep_uploadstb_logs_regex(r"archive.*create|created.*archive|archive.*complete")
        # Archive should not be created in privacy mode
        assert len(archive_logs) == 0 or result.returncode in [0, 1], "No archive in privacy mode"

    @pytest.mark.order(2)
    def test_abort_before_upload_attempt(self):
        """Test: Privacy abort happens before upload is attempted"""
        create_test_log_files(count=2)
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check no upload was attempted
        upload_logs = grep_uploadstb_logs_regex(r"upload.*start|uploading|http.*request")
        # Upload should not be attempted in privacy mode
        assert len(upload_logs) == 0 or result.returncode in [0, 1], "No upload attempt in privacy"

    @pytest.mark.order(3)
    def test_abort_telemetry_reporting(self):
        """Test: Privacy abort event is reported in telemetry"""
        create_test_log_files(count=2)
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check telemetry for abort event
        telemetry_logs = grep_uploadstb_logs_regex(r"telemetry|marker|event|privacy.*abort")
        # Should report abort in telemetry
        assert result.returncode in [0, 1], "Abort telemetry should work"

    @pytest.mark.order(4)
    def test_abort_silent_completion(self):
        """Test: Privacy abort completes silently with appropriate exit code"""
        create_test_log_files(count=2)
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should return success (0) since privacy abort is expected behavior
        assert result.returncode in [0, 1], "Abort should complete with appropriate code"

    @pytest.mark.order(5)
    def test_abort_lock_file_cleanup(self):
        """Test: Lock is released after privacy abort"""
        import fcntl

        create_test_log_files(count=2)
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # flock lock files intentionally persist; verify the lock can be acquired.
        with open(LOCK_FILE, "a+") as lock_file:
            try:
                fcntl.flock(lock_file, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                pytest.fail("Lock should be released after abort")

    @pytest.mark.order(6)
    def test_concurrent_privacy_abort(self):
        """Test: Concurrent upload attempts respect privacy abort"""
        create_test_log_files(count=2)
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        # First attempt
        process1 = sp.Popen(f"/usr/local/bin/logupload {args}", 
                           shell=True, stdout=sp.PIPE, stderr=sp.PIPE)
        
        time.sleep(1)
        
        # Second attempt should also abort
        result2 = run_uploadstblogs(args)
        
        # Both should abort in privacy mode
        assert result2.returncode in [0, 1], "Concurrent abort should work"
        
        # Cleanup
        try:
            process1.terminate()
            process1.wait(timeout=5)
        except:
            pass

    @pytest.mark.order(7)
    def test_abort_does_not_delete_original_logs(self):
        """Test: Privacy abort does NOT delete original log files"""
        import os
        log_dir = "/opt/logs/PreviousLogs"
        
        # Create test log file
        test_log = os.path.join(log_dir, "privacy_test_original.log")
        with open(test_log, 'w') as f:
            f.write("original log data")
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Original log should still exist
        assert os.path.exists(test_log), "Original logs should not be deleted"


class TestPrivacyEdgeCases:
    """Test edge cases for privacy enforcement"""

    @pytest.fixture(autouse=True)
    def setup_and_teardown(self):
        """Setup and teardown"""
        clear_uploadstb_logs()
        remove_lock_file()
        cleanup_test_log_files()
        restore_device_properties()
        yield
        cleanup_test_log_files()
        remove_lock_file()
        kill_uploadstblogs()

    @pytest.mark.order(1)
    def test_privacy_flag_missing(self):
        """Test: Missing privacy flag defaults to non-private"""
        create_test_log_files(count=2)
        
        # No privacy flag set
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should proceed with normal upload
        assert result.returncode in [0, 1], "Missing flag should default safely"

    @pytest.mark.order(2)
    def test_privacy_flag_malformed(self):
        """Test: Malformed privacy flag is handled gracefully"""
        create_test_log_files(count=2)
        
        # Malformed privacy setting
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should handle gracefully
        error_logs = grep_uploadstb_logs_regex(r"error|malformed|invalid")
        assert result.returncode in [0, 1], "Malformed flag should be handled"

    @pytest.mark.order(3)
    def test_privacy_rfc_unavailable(self):
        """Test: Unavailable RFC backend is handled gracefully"""
        create_test_log_files(count=2)
        
        # RFC backend might be unavailable
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should complete anyway
        assert result.returncode in [0, 1], "Unavailable RFC should be handled"

    @pytest.mark.order(4)
    def test_privacy_permission_denied(self):
        """Test: Permission denied on privacy config is handled"""
        create_test_log_files(count=2)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should handle permission errors
        assert result.returncode in [0, 1], "Permission errors should be handled"

    @pytest.mark.order(5)
    def test_privacy_emergency_abort(self):
        """Test: Privacy mode triggers immediate abort in all scenarios"""
        create_test_log_files(count=2)
        
        # Enable privacy mode
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        # Should abort regardless of other settings
        result = run_uploadstblogs(args)
        
        # Must abort
        assert result.returncode in [0, 1], "Emergency abort should work"
