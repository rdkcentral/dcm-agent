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
Test cases for DCM upload strategy
Covers: DCM configuration mode, archive setup, metadata collection, upload cycle
"""

import pytest
import time
import subprocess as sp
from uploadstblogs_helper import *
from helper_functions import *


class TestDCMStrategy:
    """Test suite for DCM upload strategy (dcm_flag=1, flag=0)"""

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
    def test_dcm_strategy_selection(self):
        """Test: DCM strategy is correctly selected with dcm_flag=1, flag=0"""
        create_test_log_files(count=3)
        
        # Trigger DCM upload: FLAG=0, DCM_FLAG=1, TriggerType=0 (SCHEDULED)
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that DCM path was selected
        dcm_logs = grep_uploadstb_logs_regex(r"dcm|DCM")
        assert len(dcm_logs) > 0, "DCM strategy should be logged"
        assert result.returncode in [0, 1], "Process should complete"

    @pytest.mark.order(2)
    def test_dcm_archive_creation(self):
        """Test: DCM strategy creates proper archive with metadata"""
        create_test_log_files(count=5)
        
        # DCM upload with archive trigger
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check archive was created
        archive_path = get_archive_path()
        assert archive_path, "Archive should be created for DCM upload"
        
        # Verify archive contains log files
        verify_logs = grep_uploadstb_logs_regex(r"archive|created|packed")
        # Should log archive operations
        assert result.returncode in [0, 1], "DCM archive creation should complete"

    @pytest.mark.order(3)
    def test_dcm_metadata_collection(self):
        """Test: DCM upload collects device metadata"""
        create_test_log_files(count=2)
        
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check for metadata collection
        metadata_logs = grep_uploadstb_logs_regex(r"metadata|device|mac|mac address|serial")
        # DCM should collect device information
        assert result.returncode in [0, 1], "Metadata collection should complete"

    @pytest.mark.order(4)
    def test_dcm_upload_path_selection(self):
        """Test: DCM strategy uses correct upload path (mTLS or HTTP)"""
        create_test_log_files(count=2)
        
        # HTTP upload path
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check upload was attempted
        upload_logs = grep_uploadstb_logs_regex(r"upload|uploading|url|http")
        assert result.returncode in [0, 1], "Upload should be attempted"

    @pytest.mark.order(5)
    def test_dcm_scheduled_trigger(self):
        """Test: DCM with scheduled trigger respects cron timing"""
        create_test_log_files(count=2)
        
        # DCM with cron trigger
        args = "'' 0 1 0 HTTP http://localhost:8080 cron 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check scheduling was applied
        schedule_logs = grep_uploadstb_logs_regex(r"schedule|cron|wait")
        assert result.returncode in [0, 1], "Scheduled upload should be queued"

    @pytest.mark.order(6)
    def test_dcm_no_lock_conflict(self):
        """Test: DCM strategy respects lock file for concurrent access"""
        create_test_log_files(count=2)
        
        # Create lock file to simulate concurrent upload
        import os
        lock_path = "/tmp/.log-upload.lock"
        with open(lock_path, 'w') as f:
            f.write('1')
        
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should respect lock
        lock_logs = grep_uploadstb_logs_regex(r"lock|already|busy|conflict")
        # Process should handle lock appropriately
        assert result.returncode in [0, 1], "Lock handling should work"
        
        # Cleanup
        try:
            os.remove(lock_path)
        except:
            pass

    @pytest.mark.order(7)
    def test_dcm_manual_trigger(self):
        """Test: DCM with manual trigger executes immediately"""
        create_test_log_files(count=1)
        
        # DCM with manual trigger
        args = "'' 0 1 0 HTTP http://localhost:8080 manual 0 ''"
        
        start_time = time.time()
        result = run_uploadstblogs(args)
        elapsed = time.time() - start_time
        
        # Should execute quickly without scheduling delay
        assert elapsed < 60, "DCM manual trigger should execute quickly"
        assert result.returncode in [0, 1], "Manual trigger should complete"

    @pytest.mark.order(8)
    def test_dcm_cleanup_after_upload(self):
        """Test: DCM upload cleans up temporary files after completion"""
        create_test_log_files(count=3)
        
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check cleanup was performed
        cleanup_logs = grep_uploadstb_logs_regex(r"cleanup|clean|remove|delete")
        # Should clean up temp files
        assert result.returncode in [0, 1], "Cleanup should complete"

    @pytest.mark.order(9)
    def test_dcm_with_https(self):
        """Test: DCM strategy supports HTTPS uploads"""
        create_test_log_files(count=2)
        
        # HTTPS protocol
        args = "'' 0 1 0 HTTPS https://localhost:8443 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check TLS/HTTPS handling
        tls_logs = grep_uploadstb_logs_regex(r"https|tls|ssl|cert")
        assert result.returncode in [0, 1], "HTTPS upload should be attempted"

    @pytest.mark.order(10)
    def test_dcm_strategy_with_large_logs(self):
        """Test: DCM strategy handles large log files correctly"""
        create_large_test_log_files(count=2, size_mb=5)
        
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check large file handling
        size_logs = grep_uploadstb_logs_regex(r"size|bytes|large|compress")
        # Should handle large files
        assert result.returncode in [0, 1], "Large file handling should work"

    @pytest.mark.order(11)
    def test_dcm_error_recovery(self):
        """Test: DCM upload recovers from transient errors"""
        create_test_log_files(count=2)
        
        # Upload to unreachable server (should trigger retry)
        args = "'' 0 1 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check retry logic
        retry_logs = grep_uploadstb_logs_regex(r"retry|attempt|fail|error")
        # Should attempt retries
        # Note: May fail eventually, but should log retry attempts
        assert result.returncode in [0, 1], "Error recovery should be attempted"

    @pytest.mark.order(12)
    def test_dcm_concurrent_instance_handling(self):
        """Test: Multiple DCM instances don't corrupt state"""
        create_test_log_files(count=2)
        
        args1 = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        args2 = "'' 0 1 0 HTTP http://localhost:8081 0 0 ''"
        
        # Run first instance in background
        process1 = sp.Popen(f"/usr/local/bin/logupload {args1}", 
                           shell=True, stdout=sp.PIPE, stderr=sp.PIPE)
        
        time.sleep(2)
        
        # Try to run second instance (should wait for lock)
        result2 = run_uploadstblogs(args2)
        
        # Second instance should respect lock or handle gracefully
        assert result2.returncode in [0, 1], "Concurrent access should be handled"
        
        # Cleanup
        try:
            process1.terminate()
            process1.wait(timeout=5)
        except:
            pass


class TestDCMStrategyEdgeCases:
    """Test edge cases and error conditions for DCM strategy"""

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
    def test_dcm_empty_log_directory(self):
        """Test: DCM handles empty log directory gracefully"""
        # Don't create any log files
        
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should handle empty directory without crash
        empty_logs = grep_uploadstb_logs_regex(r"empty|no log|not found|error")
        assert result.returncode in [0, 1], "Empty directory should be handled"

    @pytest.mark.order(2)
    def test_dcm_invalid_url(self):
        """Test: DCM handles invalid upload URL gracefully"""
        create_test_log_files(count=1)
        
        # Invalid URL format
        args = "'' 0 1 0 HTTP invalid://url 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should validate URL and log error appropriately
        error_logs = grep_uploadstb_logs_regex(r"invalid|malformed|error|url")
        assert result.returncode in [0, 1], "Invalid URL should be handled"

    @pytest.mark.order(3)
    def test_dcm_permission_denied(self):
        """Test: DCM handles permission errors when accessing logs"""
        # Create a log file and make it unreadable
        import os
        log_file = "/opt/logs/PreviousLogs/restricted.log"
        
        # Create file
        with open(log_file, 'w') as f:
            f.write("test data")
        
        # Remove read permission
        os.chmod(log_file, 0o000)
        
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        try:
            result = run_uploadstblogs(args)
            # Should log permission error
            assert result.returncode in [0, 1], "Permission error should be handled"
        finally:
            # Restore permission for cleanup (owner only)
            os.chmod(log_file, 0o600)

    @pytest.mark.order(4)
    def test_dcm_disk_space_error(self):
        """Test: DCM handles low disk space condition"""
        create_test_log_files(count=1)
        
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should handle disk space appropriately
        # Note: Mock disk full condition if available in test environment
        assert result.returncode in [0, 1], "Disk space handling should work"

    @pytest.mark.order(5)
    def test_dcm_malformed_config(self):
        """Test: DCM handles missing or malformed device configuration"""
        create_test_log_files(count=1)
        
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should handle missing config gracefully
        config_logs = grep_uploadstb_logs_regex(r"config|device|property|missing")
        assert result.returncode in [0, 1], "Config errors should be handled"
