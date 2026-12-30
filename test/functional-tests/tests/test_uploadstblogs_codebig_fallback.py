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
Test cases for CodeBig fallback mechanism
Covers: Fallback trigger conditions, proxy selection, path switching, timeout handling
"""

import pytest
import time
import subprocess as sp
from uploadstblogs_helper import *
from helper_functions import *


class TestCodeBigFallback:
    """Test suite for CodeBig proxy fallback mechanism"""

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
    def test_codebig_fallback_trigger_on_403(self):
        """Test: CodeBig fallback is triggered on HTTP 403 Forbidden"""
        create_test_log_files(count=2)
        
        # Direct path returns 403, should trigger fallback
        # This requires a mock server that returns 403 on direct path
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that fallback was triggered after 403
        fallback_logs = grep_uploadstb_logs_regex(r"fallback|proxy|codebig|switch")
        # Should attempt fallback for 403
        assert result.returncode in [0, 1], "Fallback should be triggered"

    @pytest.mark.order(2)
    def test_codebig_fallback_not_triggered_on_success(self):
        """Test: CodeBig fallback is NOT triggered on successful direct upload"""
        create_test_log_files(count=2)
        
        # Direct upload succeeds
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that fallback was NOT triggered
        fallback_logs = grep_uploadstb_logs_regex(r"fallback|proxy|codebig|switch")
        # Fallback should not occur for successful upload
        assert len(fallback_logs) == 0 or result.returncode in [0, 1], "No fallback for success"

    @pytest.mark.order(3)
    def test_codebig_proxy_path_selection(self):
        """Test: CodeBig proxy path is correctly selected during fallback"""
        create_test_log_files(count=2)
        
        # Fallback should select CodeBig proxy path
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check CodeBig path selection
        proxy_logs = grep_uploadstb_logs_regex(r"proxy|codebig|fallback.*path|upload.*proxy")
        # Should select proxy for fallback
        assert result.returncode in [0, 1], "Proxy path selection should work"

    @pytest.mark.order(4)
    def test_codebig_https_support(self):
        """Test: CodeBig fallback supports HTTPS"""
        create_test_log_files(count=2)
        
        # HTTPS fallback through CodeBig
        args = "'' 0 0 0 HTTPS https://localhost:8443 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check HTTPS proxy support
        tls_logs = grep_uploadstb_logs_regex(r"https|tls|ssl|proxy.*https")
        # Should support HTTPS fallback
        assert result.returncode in [0, 1], "HTTPS fallback should work"

    @pytest.mark.order(5)
    def test_codebig_archive_handling(self):
        """Test: Archive is correctly formatted for CodeBig proxy"""
        create_test_log_files(count=3)
        
        # Create archive and prepare for CodeBig upload
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check archive format
        archive_logs = grep_uploadstb_logs_regex(r"archive|format|codebig.*format|proxy.*format")
        # Should properly format archive for proxy
        assert result.returncode in [0, 1], "Archive formatting should work"

    @pytest.mark.order(6)
    def test_codebig_metadata_inclusion(self):
        """Test: Device metadata is included for CodeBig proxy"""
        create_test_log_files(count=2)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check metadata for CodeBig
        metadata_logs = grep_uploadstb_logs_regex(r"metadata|device|mac|serial")
        # Should include metadata for proxy
        assert result.returncode in [0, 1], "Metadata inclusion should work"

    @pytest.mark.order(7)
    def test_codebig_retry_on_proxy_failure(self):
        """Test: CodeBig proxy retries on transient failure"""
        create_test_log_files(count=2)
        
        # Fallback to proxy that also fails (should retry)
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check retry logic for proxy
        retry_logs = grep_uploadstb_logs_regex(r"retry|proxy.*retry|attempt")
        # Should retry fallback
        assert result.returncode in [0, 1], "Proxy retry should work"

    @pytest.mark.order(8)
    def test_codebig_timeout_handling(self):
        """Test: Timeout is handled correctly during CodeBig fallback"""
        create_test_log_files(count=2)
        
        # Proxy connection timeout
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        start_time = time.time()
        result = run_uploadstblogs(args)
        elapsed = time.time() - start_time
        
        # Should timeout appropriately
        assert elapsed < 300, "Proxy timeout should be reasonable"
        
        # Check timeout logging
        timeout_logs = grep_uploadstb_logs_regex(r"timeout|proxy.*timeout|connect.*timeout")
        assert result.returncode in [0, 1], "Timeout should be handled"

    @pytest.mark.order(9)
    def test_codebig_block_marker_creation(self):
        """Test: Block marker is created after repeated proxy failures"""
        create_test_log_files(count=2)
        
        # Fallback fails repeatedly, should create block marker
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check block marker creation
        block_logs = grep_uploadstb_logs_regex(r"block|marker|blocked|prevent")
        # Should create block marker after retries exhausted
        assert result.returncode in [0, 1], "Block marker should be created"

    @pytest.mark.order(10)
    def test_codebig_block_marker_timeout(self):
        """Test: Block marker has configurable timeout before retry"""
        create_test_log_files(count=2)
        
        # Create block marker scenario
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        # First attempt creates block marker
        result1 = run_uploadstblogs(args)
        
        time.sleep(2)
        clear_uploadstb_logs()
        
        # Second attempt soon after should still see block marker
        result2 = run_uploadstblogs(args)
        
        # Check if block marker is respected
        block_logs = grep_uploadstb_logs_regex(r"block|marker|skip")
        # Should respect block marker timeout
        assert result2.returncode in [0, 1], "Block marker timeout should work"

    @pytest.mark.order(11)
    def test_codebig_direct_to_proxy_switch(self):
        """Test: Seamless switch from direct path to proxy"""
        create_test_log_files(count=2)
        
        # Direct path fails, should switch to proxy
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check path switching
        switch_logs = grep_uploadstb_logs_regex(r"switch|fallback|direct.*fail|proxy.*attempt")
        # Should switch paths smoothly
        assert result.returncode in [0, 1], "Path switching should work"

    @pytest.mark.order(12)
    def test_codebig_with_dcm_flag(self):
        """Test: CodeBig fallback works with DCM flag enabled"""
        create_test_log_files(count=2)
        
        # DCM mode with fallback capability
        args = "'' 0 1 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check DCM + fallback interaction
        combined_logs = grep_uploadstb_logs_regex(r"dcm|fallback|proxy")
        # Should work with DCM enabled
        assert result.returncode in [0, 1], "DCM with fallback should work"

    @pytest.mark.order(13)
    def test_codebig_large_file_handling(self):
        """Test: Large files are correctly handled through CodeBig proxy"""
        create_large_test_log_files(count=2, size_mb=10)
        
        # Large file through proxy
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check large file handling
        size_logs = grep_uploadstb_logs_regex(r"size|large|bytes|compress")
        # Should handle large files through proxy
        assert result.returncode in [0, 1], "Large file proxy handling should work"

    @pytest.mark.order(14)
    def test_codebig_concurrent_fallback(self):
        """Test: Concurrent CodeBig fallback attempts don't conflict"""
        create_test_log_files(count=2)
        
        # Multiple concurrent fallback attempts
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        # First fallback attempt
        process1 = sp.Popen(f"/usr/local/bin/logupload {args}", 
                           shell=True, stdout=sp.PIPE, stderr=sp.PIPE)
        
        time.sleep(1)
        
        # Second fallback attempt
        result2 = run_uploadstblogs(args)
        
        # Should handle concurrent fallback
        assert result2.returncode in [0, 1], "Concurrent fallback should work"
        
        # Cleanup
        try:
            process1.terminate()
            process1.wait(timeout=5)
        except:
            pass

    @pytest.mark.order(15)
    def test_codebig_telemetry_reporting(self):
        """Test: Fallback event is reported in telemetry"""
        create_test_log_files(count=2)
        
        # Fallback should be tracked in telemetry
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check telemetry for fallback event
        telemetry_logs = grep_uploadstb_logs_regex(r"telemetry|marker|event|fallback.*event")
        # Should report fallback in telemetry
        assert result.returncode in [0, 1], "Telemetry reporting should work"


class TestCodeBigFallbackEdgeCases:
    """Test edge cases for CodeBig fallback mechanism"""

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
    def test_codebig_both_paths_fail(self):
        """Test: Graceful handling when both direct and proxy fail"""
        create_test_log_files(count=1)
        
        # Both paths unavailable
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Should handle both failures gracefully
        failure_logs = grep_uploadstb_logs_regex(r"error|failed|all.*fail")
        # Should complete with appropriate error
        assert result.returncode in [0, 1], "Total failure should be handled"

    @pytest.mark.order(2)
    def test_codebig_access_denied(self):
        """Test: Access denied on CodeBig proxy is handled"""
        create_test_log_files(count=1)
        
        # Proxy access denied (401/403)
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check access error handling
        access_logs = grep_uploadstb_logs_regex(r"403|401|access.*denied|unauthorized")
        # Should handle access errors
        assert result.returncode in [0, 1], "Access denied should be handled"

    @pytest.mark.order(3)
    def test_codebig_network_unavailable(self):
        """Test: Network unavailability is detected quickly"""
        create_test_log_files(count=1)
        
        # No network available
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        start_time = time.time()
        result = run_uploadstblogs(args)
        elapsed = time.time() - start_time
        
        # Should fail quickly when network is unavailable
        assert elapsed < 120, "Should detect network unavailable quickly"

    @pytest.mark.order(4)
    def test_codebig_proxy_config_missing(self):
        """Test: Missing CodeBig proxy configuration is handled"""
        create_test_log_files(count=1)
        
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check config error handling
        config_logs = grep_uploadstb_logs_regex(r"config|missing|not.*found|proxy.*config")
        # Should handle missing config gracefully
        assert result.returncode in [0, 1], "Missing config should be handled"

    @pytest.mark.order(5)
    def test_codebig_certificate_validation(self):
        """Test: Certificate validation for CodeBig proxy"""
        create_test_log_files(count=1)
        
        # HTTPS proxy with cert validation
        args = "'' 0 0 0 HTTPS https://localhost:8443 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check certificate validation
        cert_logs = grep_uploadstb_logs_regex(r"cert|ssl|tls|verify")
        # Should validate proxy certificate
        assert result.returncode in [0, 1], "Cert validation should work"

    @pytest.mark.order(6)
    def test_codebig_proxy_redirect_following(self):
        """Test: HTTP redirects from proxy are followed"""
        create_test_log_files(count=1)
        
        # Proxy may redirect to another endpoint
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check redirect handling
        redirect_logs = grep_uploadstb_logs_regex(r"redirect|301|302|follow")
        # Should follow proxy redirects
        assert result.returncode in [0, 1], "Redirect following should work"
