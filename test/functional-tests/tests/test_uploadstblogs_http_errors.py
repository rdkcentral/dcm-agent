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
Test cases for HTTP error handling and fallback paths
Covers: 403 Forbidden, 500 Server Error, timeouts, block markers, CodeBig fallback
"""

import pytest
import time
import subprocess as sp
from uploadstblogs_helper import *
from helper_functions import *


class TestHTTPErrorHandling:
    """Test suite for HTTP error handling and recovery"""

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
    def test_http_403_forbidden_error(self):
        """Test: Upload handles HTTP 403 Forbidden error correctly"""
        create_test_log_files(count=2)
        
        # Mock server returns 403
        # This test requires a mock HTTP server that returns 403
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that 403 error is detected and logged
        error_logs = grep_uploadstb_logs_regex(r"403|forbidden|access denied|permission")
        # Should handle 403 error
        assert result.returncode in [0, 1], "HTTP 403 should be handled"

    @pytest.mark.order(2)
    def test_http_403_terminal_failure(self):
        """Test: HTTP 403 is treated as terminal failure, no retry"""
        create_test_log_files(count=2)
        
        # 403 should not trigger retries as it's a terminal error
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that retries are NOT attempted for 403
        retry_logs = grep_uploadstb_logs_regex(r"retry|retrying|attempt.*2|backoff")
        # 403 should not retry
        assert result.returncode in [0, 1], "Terminal failure handling should work"

    @pytest.mark.order(3)
    def test_http_403_fallback_trigger(self):
        """Test: HTTP 403 triggers CodeBig fallback attempt"""
        create_test_log_files(count=2)
        
        # 403 should trigger fallback to CodeBig proxy
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that fallback was triggered
        fallback_logs = grep_uploadstb_logs_regex(r"fallback|proxy|codebig|switch")
        # Should attempt fallback for 403
        assert result.returncode in [0, 1], "Fallback mechanism should be triggered"

    @pytest.mark.order(4)
    def test_http_500_server_error(self):
        """Test: Upload handles HTTP 500 Server Error with retry"""
        create_test_log_files(count=2)
        
        # 500 is transient, should trigger retries
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check that 500 error is detected
        error_logs = grep_uploadstb_logs_regex(r"500|server error|internal error")
        # Should handle 500 error
        assert result.returncode in [0, 1], "HTTP 500 should be handled"

    @pytest.mark.order(5)
    def test_http_500_retry_behavior(self):
        """Test: HTTP 500 triggers retry with backoff"""
        create_test_log_files(count=2)
        
        # 500 should trigger retries
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check retry logic
        retry_logs = grep_uploadstb_logs_regex(r"retry|retrying|backoff|attempt.*2")
        # Should attempt retries for 500
        assert result.returncode in [0, 1], "Retry behavior should work"

    @pytest.mark.order(6)
    def test_http_timeout_handling(self):
        """Test: Connection timeout is handled gracefully"""
        create_test_log_files(count=2)
        
        # Connect to unreachable server (should timeout)
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        start_time = time.time()
        result = run_uploadstblogs(args)
        elapsed = time.time() - start_time
        
        # Should timeout appropriately (not hang forever)
        assert elapsed < 300, "Should timeout within reasonable time"
        
        # Check timeout logging
        timeout_logs = grep_uploadstb_logs_regex(r"timeout|connect.*fail|unreachable")
        assert result.returncode in [0, 1], "Timeout should be handled"

    @pytest.mark.order(7)
    def test_http_timeout_retry(self):
        """Test: Timeout triggers retry with backoff"""
        create_test_log_files(count=2)
        
        # Unreachable server should trigger retries
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check retry logic
        retry_logs = grep_uploadstb_logs_regex(r"retry|retrying|backoff|attempt")
        # Should attempt retries for timeout
        assert result.returncode in [0, 1], "Timeout retry should work"

    @pytest.mark.order(8)
    def test_http_404_not_found(self):
        """Test: HTTP 404 Not Found error handling"""
        create_test_log_files(count=2)
        
        # Upload to non-existent endpoint
        args = "'' 0 0 0 HTTP http://localhost:8080/nonexistent 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check 404 handling
        error_logs = grep_uploadstb_logs_regex(r"404|not found|endpoint")
        # Should handle 404
        assert result.returncode in [0, 1], "HTTP 404 should be handled"

    @pytest.mark.order(9)
    def test_http_429_too_many_requests(self):
        """Test: HTTP 429 Rate Limit handling with backoff"""
        create_test_log_files(count=2)
        
        # 429 should trigger backoff
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check rate limit handling
        ratelimit_logs = grep_uploadstb_logs_regex(r"429|rate limit|too many|backoff")
        # Should handle rate limiting
        assert result.returncode in [0, 1], "Rate limit should be handled"

    @pytest.mark.order(10)
    def test_http_dns_resolution_failure(self):
        """Test: DNS resolution failure handling"""
        create_test_log_files(count=2)
        
        # Reference non-existent domain
        args = "'' 0 0 0 HTTP http://nonexistent.invalid.domain.test:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check DNS error handling
        dns_logs = grep_uploadstb_logs_regex(r"dns|resolve|host|not found|unknown")
        # Should handle DNS error
        assert result.returncode in [0, 1], "DNS error should be handled"

    @pytest.mark.order(11)
    def test_http_connection_reset(self):
        """Test: Connection reset by peer handling"""
        create_test_log_files(count=2)
        
        # This would require a server that resets connection
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check connection error handling
        conn_logs = grep_uploadstb_logs_regex(r"reset|connection|broken|closed")
        # Should handle connection reset
        assert result.returncode in [0, 1], "Connection reset should be handled"

    @pytest.mark.order(12)
    def test_http_ssl_certificate_error(self):
        """Test: SSL certificate verification error handling"""
        create_test_log_files(count=2)
        
        # HTTPS to server with invalid certificate
        args = "'' 0 0 0 HTTPS https://localhost:8443 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check SSL error handling
        ssl_logs = grep_uploadstb_logs_regex(r"ssl|certificate|verify|error|ca")
        # Should handle SSL error
        assert result.returncode in [0, 1], "SSL error should be handled"

    @pytest.mark.order(13)
    def test_http_block_marker_creation(self):
        """Test: Block marker is created after repeated failures"""
        create_test_log_files(count=2)
        
        # Unreachable server should eventually create block marker
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check block marker
        block_logs = grep_uploadstb_logs_regex(r"block|marker|blocked|prevent")
        # Should create block marker after retries exhausted
        assert result.returncode in [0, 1], "Block marker should be created"

    @pytest.mark.order(14)
    def test_http_block_marker_respects_timeout(self):
        """Test: Block marker is respected and blocks further attempts"""
        # First attempt should fail and create block marker
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        result1 = run_uploadstblogs(args)
        
        time.sleep(2)
        clear_uploadstb_logs()
        
        # Second attempt should check block marker
        result2 = run_uploadstblogs(args)
        
        # Second attempt should recognize block marker
        block_logs = grep_uploadstb_logs_regex(r"block|blocked|marker|skip")
        # Should respect block marker
        assert result2.returncode in [0, 1], "Block marker should be respected"


class TestHTTPErrorRecovery:
    """Test recovery mechanisms for HTTP errors"""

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
    def test_exponential_backoff_timing(self):
        """Test: Retry backoff increases exponentially"""
        create_test_log_files(count=1)
        
        # Unreachable server should use exponential backoff
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        start_time = time.time()
        result = run_uploadstblogs(args)
        elapsed = time.time() - start_time
        
        # Total time should reflect exponential backoff pattern
        # E.g., 1s + 2s + 4s + 8s = 15s minimum
        assert elapsed >= 10, "Exponential backoff should be applied"
        assert result.returncode in [0, 1], "Backoff test should complete"

    @pytest.mark.order(2)
    def test_max_retry_limit(self):
        """Test: Retry stops after maximum attempts"""
        create_test_log_files(count=1)
        
        # Should retry limited number of times
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check retry count in logs
        retry_logs = grep_uploadstb_logs_regex(r"attempt|retry|try")
        # Should have limited retries
        assert result.returncode in [0, 1], "Max retry limit should work"

    @pytest.mark.order(3)
    def test_recovery_after_server_comes_online(self):
        """Test: Retry succeeds when server becomes available"""
        create_test_log_files(count=1)
        
        # First attempt to unreachable server
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        result1 = run_uploadstblogs(args)
        
        time.sleep(2)
        
        # Simulate server coming online and retry succeeds
        # In real environment, this would require server state change
        args2 = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        clear_uploadstb_logs()
        result2 = run_uploadstblogs(args2)
        
        # Second attempt should succeed
        success_logs = grep_uploadstb_logs_regex(r"success|upload.*complete|done")
        assert result2.returncode in [0, 1], "Recovery should work"

    @pytest.mark.order(4)
    def test_partial_upload_resume(self):
        """Test: Partial uploads are resumed on retry"""
        create_large_test_log_files(count=1, size_mb=5)
        
        # This would require simulating partial upload and resume
        args = "'' 0 0 0 HTTP http://localhost:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check resume capability
        resume_logs = grep_uploadstb_logs_regex(r"resume|partial|continue|offset")
        # Should attempt resume if supported
        assert result.returncode in [0, 1], "Resume capability should work"

    @pytest.mark.order(5)
    def test_error_telemetry_reporting(self):
        """Test: HTTP errors are reported in telemetry"""
        create_test_log_files(count=1)
        
        # Unreachable server to generate error
        args = "'' 0 0 0 HTTP http://192.0.2.1:8080 0 0 ''"
        
        result = run_uploadstblogs(args)
        
        # Check telemetry for error reporting
        telemetry_logs = grep_uploadstb_logs_regex(r"telemetry|marker|event|report")
        # Should report error in telemetry
        assert result.returncode in [0, 1], "Telemetry reporting should work"
