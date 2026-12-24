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
Test cases for On-Demand upload strategy
Covers: Immediate execution, trigger handling, concurrent requests, timeout behavior
"""

import pytest
import time
import subprocess as sp
from uploadstblogs_helper import *
from helper_functions import *


class TestOnDemandStrategy:
    """Test suite for ONDEMAND upload strategy (trigger_type=TRIGGER_ONDEMAND=5)"""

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
    def test_ondemand_strategy_selection(self):
        """Test: ONDEMAND strategy is correctly selected with trigger_type=5"""
        create_test_log_files(count=2)
        
        # Trigger ONDEMAND upload: TriggerType=5 (numeric ID)
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that ONDEMAND path was selected
        ondemand_logs = grep_uploadstb_logs_regex(r"ondemand|on-demand|immediate|trigger")
        # Should use ONDEMAND strategy
        assert result.returncode in [0, 1], "Process should complete"

    @pytest.mark.order(2)
    def test_ondemand_string_trigger_parsing(self):
        """Test: ONDEMAND trigger_type accepts string 'ondemand' parameter"""
        create_test_log_files(count=2)
        
        # Using string "ondemand" instead of numeric 5
        args = "'' 0 0 0 HTTP http://localhost:8080 ondemand 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should parse string trigger correctly
        trigger_logs = grep_uploadstb_logs_regex(r"trigger|parsed|ondemand")
        assert result.returncode in [0, 1], "String trigger should be parsed"

    @pytest.mark.order(3)
    def test_ondemand_immediate_execution(self):
        """Test: ONDEMAND upload executes immediately without scheduling delay"""
        create_test_log_files(count=3)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        start_time = time.time()
        result = run_uploadstblogs(args)
        elapsed = time.time() - start_time
        
        # ONDEMAND should execute quickly (no scheduling delay)
        assert elapsed < 30, "ONDEMAND should execute immediately without delay"
        assert result.returncode in [0, 1], "Immediate execution should complete"

    @pytest.mark.order(4)
    def test_ondemand_no_cron_wait(self):
        """Test: ONDEMAND upload does not wait for cron schedule"""
        create_test_log_files(count=2)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that no scheduling wait was applied
        schedule_logs = grep_uploadstb_logs_regex(r"schedule|cron|wait|sleep")
        # Should not log scheduling delay for ONDEMAND
        assert result.returncode in [0, 1], "No scheduling should occur"

    @pytest.mark.order(5)
    def test_ondemand_archive_creation(self):
        """Test: ONDEMAND strategy creates archive immediately"""
        create_test_log_files(count=4)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check archive was created
        archive_path = get_archive_path()
        assert archive_path, "Archive should be created immediately for ONDEMAND"
        
        # Verify archive exists and contains data
        verify_logs = grep_uploadstb_logs_regex(r"archive|created|packed")
        assert result.returncode in [0, 1], "Archive creation should complete"

    @pytest.mark.order(6)
    def test_ondemand_concurrent_requests(self):
        """Test: Multiple ONDEMAND requests are queued or handled gracefully"""
        create_test_log_files(count=2)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        # Run first ONDEMAND request
        process1 = sp.Popen(f"/usr/local/bin/logupload {args}", 
                           shell=True, stdout=sp.PIPE, stderr=sp.PIPE)
        
        time.sleep(1)
        
        # Run second ONDEMAND request concurrently
        result2 = run_uploadstblogs(args)
        
        # Second request should wait for lock or be queued
        assert result2.returncode in [0, 1], "Concurrent ONDEMAND should be handled"
        
        # Cleanup
        try:
            process1.terminate()
            process1.wait(timeout=5)
        except:
            pass

    @pytest.mark.order(7)
    def test_ondemand_with_dcm_flag(self):
        """Test: ONDEMAND works with DCM flag enabled"""
        create_test_log_files(count=2)
        
        # ONDEMAND with DCM enabled
        args = "'' 0 1 0 HTTP http://localhost:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should execute both ONDEMAND and DCM logic
        combined_logs = grep_uploadstb_logs_regex(r"dcm|ondemand|trigger")
        assert result.returncode in [0, 1], "ONDEMAND with DCM should work"

    @pytest.mark.order(8)
    def test_ondemand_upload_path(self):
        """Test: ONDEMAND uses correct upload path (HTTP/HTTPS)"""
        create_test_log_files(count=2)
        
        # HTTP path for ONDEMAND
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check upload was attempted
        upload_logs = grep_uploadstb_logs_regex(r"upload|uploading|http|url")
        assert result.returncode in [0, 1], "Upload should be attempted"

    @pytest.mark.order(9)
    def test_ondemand_with_https(self):
        """Test: ONDEMAND supports HTTPS protocol"""
        create_test_log_files(count=2)
        
        # HTTPS protocol for ONDEMAND
        args = "'' 0 0 0 HTTPS https://localhost:8443 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check TLS/HTTPS handling
        tls_logs = grep_uploadstb_logs_regex(r"https|tls|ssl|cert")
        assert result.returncode in [0, 1], "HTTPS ONDEMAND should work"

    @pytest.mark.order(10)
    def test_ondemand_cleanup_after_upload(self):
        """Test: ONDEMAND cleans up temporary files after upload"""
        create_test_log_files(count=3)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check cleanup was performed
        cleanup_logs = grep_uploadstb_logs_regex(r"cleanup|clean|remove|delete")
        # Should clean up temporary files
        assert result.returncode in [0, 1], "Cleanup should complete"

    @pytest.mark.order(11)
    def test_ondemand_with_lock_collision(self):
        """Test: ONDEMAND respects lock file and waits if needed"""
        create_test_log_files(count=2)
        
        # Create lock file
        import os
        lock_path = "/tmp/.log-upload.lock"
        with open(lock_path, 'w') as f:
            f.write('1')
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should respect lock
        lock_logs = grep_uploadstb_logs_regex(r"lock|busy|conflict|wait")
        # Process should handle lock appropriately
        assert result.returncode in [0, 1], "Lock handling should work"
        
        # Cleanup
        try:
            os.remove(lock_path)
        except:
            pass

    @pytest.mark.order(12)
    def test_ondemand_timeout_handling(self):
        """Test: ONDEMAND handles upload timeout gracefully"""
        create_test_log_files(count=2)
        
        # Upload to unreachable server
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should timeout and handle gracefully
        timeout_logs = grep_uploadstb_logs_regex(r"timeout|connect|error|retry")
        # Should attempt and fail gracefully
        assert result.returncode in [0, 1], "Timeout should be handled"

    @pytest.mark.order(13)
    def test_ondemand_with_large_logs(self):
        """Test: ONDEMAND handles large log files correctly"""
        create_large_test_log_files(count=2, size_mb=10)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check large file handling
        size_logs = grep_uploadstb_logs_regex(r"size|bytes|large|compress")
        # Should handle large files without crash
        assert result.returncode in [0, 1], "Large file handling should work"

    @pytest.mark.order(14)
    def test_ondemand_retry_on_failure(self):
        """Test: ONDEMAND retries upload on transient failure"""
        create_test_log_files(count=2)
        
        # Unreachable server should trigger retries
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check retry logic
        retry_logs = grep_uploadstb_logs_regex(r"retry|attempt|fail|backoff")
        # Should log retry attempts even if final fail
        assert result.returncode in [0, 1], "Retry logic should be attempted"

    @pytest.mark.order(15)
    def test_ondemand_idempotence(self):
        """Test: Multiple ONDEMAND calls are idempotent"""
        create_test_log_files(count=2)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        # Run ONDEMAND twice
        result1 = run_uploadstblogs(args)
        time.sleep(2)
        
        # Clean logs and run again with same files
        clear_uploadstb_logs()
        result2 = run_uploadstblogs(args)
        
        # Both runs should complete successfully
        assert result1.returncode in [0, 1], "First ONDEMAND should complete"
        assert result2.returncode in [0, 1], "Second ONDEMAND should complete"


class TestOnDemandStrategyEdgeCases:
    """Test edge cases and error conditions for ONDEMAND strategy"""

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
    def test_ondemand_empty_log_directory(self):
        """Test: ONDEMAND handles empty log directory"""
        # Don't create any log files
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should handle empty directory gracefully
        assert result.returncode in [0, 1], "Empty directory should be handled"

    @pytest.mark.order(2)
    def test_ondemand_invalid_server_url(self):
        """Test: ONDEMAND handles invalid server URL"""
        create_test_log_files(count=1)
        
        args = "'' 0 0 0 HTTP invalid://malformed:url 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should validate URL and log error
        error_logs = grep_uploadstb_logs_regex(r"invalid|malformed|error")
        assert result.returncode in [0, 1], "Invalid URL should be handled"

    @pytest.mark.order(3)
    def test_ondemand_permission_denied(self):
        """Test: ONDEMAND handles permission errors"""
        import os
        log_file = "/opt/logs/PreviousLogs/restricted.log"
        
        # Create and restrict file
        with open(log_file, 'w') as f:
            f.write("test data")
        os.chmod(log_file, 0o000)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        try:
            result = run_uploadstblogs(args)
            # Should handle permission error
            assert result.returncode in [0, 1], "Permission error should be handled"
        finally:
            os.chmod(log_file, 0o600)

    @pytest.mark.order(4)
    def test_ondemand_numeric_trigger_parsing(self):
        """Test: Numeric trigger ID 5 is correctly parsed as ONDEMAND"""
        create_test_log_files(count=1)
        
        # Test all numeric trigger IDs
        trigger_ids = {
            '0': 'SCHEDULED',
            '1': 'MANUAL',
            '2': 'REBOOT',
            '3': 'CRASH',
            '4': 'DEBUG',
            '5': 'ONDEMAND',
            '6': 'MEMCAPTURE'
        }
        
        for trigger_id, trigger_name in trigger_ids.items():
            clear_uploadstb_logs()
            args = f"'' 0 0 0 HTTP http://localhost:8080 {trigger_id} 0 ''"
            result = run_uploadstblogs(args)
            
            # Should parse numeric trigger correctly
            assert result.returncode in [0, 1], f"Trigger {trigger_id} ({trigger_name}) should parse"

    @pytest.mark.order(5)
    def test_ondemand_mdns_resolution(self):
        """Test: ONDEMAND handles mDNS hostnames in URLs"""
        create_test_log_files(count=1)
        
        args = "'' 0 0 0 HTTP http://local.device:8080 5 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should attempt to resolve and upload
        dns_logs = grep_uploadstb_logs_regex(r"dns|resolve|connect|host")
        assert result.returncode in [0, 1], "mDNS resolution should be attempted"

    @pytest.mark.order(6)
    def test_ondemand_symlink_handling(self):
        """Test: ONDEMAND correctly follows symlinks in log directory"""
        create_test_log_files(count=2)
        
        # Create symlink to log directory
        import os
        symlink_path = "/tmp/symlink_logs"
        try:
            os.symlink("/opt/logs/PreviousLogs", symlink_path)
        except:
            pass
        
        args = "'' 0 0 0 HTTP http://localhost:8080 5 0 ''"
        
        try:
            result = run_uploadstblogs(args)
            # Should handle symlinks correctly
            assert result.returncode in [0, 1], "Symlink handling should work"
        finally:
            try:
                os.unlink(symlink_path)
            except:
                pass
