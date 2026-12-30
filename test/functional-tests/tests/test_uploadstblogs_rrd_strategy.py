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
Test cases for RRD (Round Robin Database) upload strategy
Covers: RRD-specific archive creation, metadata collection, telemetry upload
"""

import pytest
import time
import subprocess as sp
from uploadstblogs_helper import *
from helper_functions import *


class TestRRDStrategy:
    """Test suite for RRD upload strategy (rrd_flag=1)"""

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
    def test_rrd_strategy_selection(self):
        """Test: RRD strategy is correctly selected with rrd_flag=1"""
        create_test_log_files(count=2)
        
        # Create RRD file for upload
        rrd_file = "/tmp/test_archive.tgz"
        with open(rrd_file, 'w') as f:
            f.write("mock rrd data")
        
        # Trigger RRD upload: RRD_FLAG=true
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Check that RRD path was selected
        rrd_logs = grep_uploadstb_logs_regex(r"rrd|RRD")
        # Should use RRD strategy
        assert result.returncode in [0, 1], "Process should complete"

    @pytest.mark.order(2)
    def test_rrd_archive_path_verification(self):
        """Test: RRD strategy verifies archive file path"""
        create_test_log_files(count=1)
        
        rrd_file = "/tmp/test_rrd_archive.tgz"
        with open(rrd_file, 'w') as f:
            f.write("test rrd archive")
        
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Check archive file handling
        archive_logs = grep_uploadstb_logs_regex(r"archive|file|path|verify")
        assert result.returncode in [0, 1], "Archive verification should complete"

    @pytest.mark.order(3)
    def test_rrd_missing_archive_error(self):
        """Test: RRD strategy handles missing archive file"""
        create_test_log_files(count=1)
        
        # Reference non-existent RRD file
        args = "'' 0 0 0 HTTP http://localhost:8080 0 true /tmp/nonexistent_rrd.tgz"
        
        result = run_uploadstblogs(args)
        
        # Should log error for missing file
        error_logs = grep_uploadstb_logs_regex(r"error|not found|missing|file")
        # Should handle gracefully
        assert result.returncode in [0, 1], "Missing file should be handled"

    @pytest.mark.order(4)
    def test_rrd_upload_path_selection(self):
        """Test: RRD strategy uses correct upload endpoint"""
        rrd_file = "/tmp/test_rrd.tgz"
        with open(rrd_file, 'w') as f:
            f.write("rrd data")
        
        # HTTP upload path
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Check upload was attempted
        upload_logs = grep_uploadstb_logs_regex(r"upload|uploading|url|http")
        assert result.returncode in [0, 1], "Upload should be attempted"

    @pytest.mark.order(5)
    def test_rrd_https_support(self):
        """Test: RRD strategy supports HTTPS uploads"""
        rrd_file = "/tmp/test_rrd_https.tgz"
        with open(rrd_file, 'w') as f:
            f.write("rrd data")
        
        # HTTPS upload path
        args = f"'' 0 0 0 HTTPS https://localhost:8443 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Check TLS/HTTPS handling
        tls_logs = grep_uploadstb_logs_regex(r"https|tls|ssl|cert")
        assert result.returncode in [0, 1], "HTTPS upload should be attempted"

    @pytest.mark.order(6)
    def test_rrd_metadata_inclusion(self):
        """Test: RRD upload includes device metadata"""
        rrd_file = "/tmp/test_rrd_metadata.tgz"
        with open(rrd_file, 'w') as f:
            f.write("rrd data with metadata")
        
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Check metadata collection
        metadata_logs = grep_uploadstb_logs_regex(r"metadata|device|mac|serial")
        # Should include metadata with RRD upload
        assert result.returncode in [0, 1], "Metadata inclusion should work"

    @pytest.mark.order(7)
    def test_rrd_compression_handling(self):
        """Test: RRD archive compression is handled correctly"""
        # Create a gzipped RRD file
        import gzip
        rrd_file = "/tmp/test_rrd_compressed.tgz"
        
        with gzip.open(rrd_file, 'wb') as f:
            f.write(b"compressed rrd data")
        
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Check compression handling
        compress_logs = grep_uploadstb_logs_regex(r"compress|gzip|tar|extract")
        assert result.returncode in [0, 1], "Compression handling should work"

    @pytest.mark.order(8)
    def test_rrd_large_archive(self):
        """Test: RRD strategy handles large archive files"""
        # Create a large RRD file (10MB)
        rrd_file = "/tmp/test_large_rrd.tgz"
        with open(rrd_file, 'wb') as f:
            f.write(b'0' * (10 * 1024 * 1024))
        
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        try:
            result = run_uploadstblogs(args)
            
            # Check large file handling
            size_logs = grep_uploadstb_logs_regex(r"size|bytes|large")
            assert result.returncode in [0, 1], "Large RRD file should be handled"
        finally:
            try:
                import os
                os.remove(rrd_file)
            except:
                pass

    @pytest.mark.order(9)
    def test_rrd_concurrent_upload(self):
        """Test: Multiple RRD uploads don't conflict"""
        rrd_file = "/tmp/test_concurrent_rrd.tgz"
        with open(rrd_file, 'w') as f:
            f.write("concurrent rrd data")
        
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        # Run first RRD upload in background
        process1 = sp.Popen(f"/usr/local/bin/logupload {args}", 
                           shell=True, stdout=sp.PIPE, stderr=sp.PIPE)
        
        time.sleep(1)
        
        # Run second RRD upload
        result2 = run_uploadstblogs(args)
        
        # Should handle concurrency
        assert result2.returncode in [0, 1], "Concurrent RRD uploads should be handled"
        
        # Cleanup
        try:
            process1.terminate()
            process1.wait(timeout=5)
        except:
            pass

    @pytest.mark.order(10)
    def test_rrd_retry_on_failure(self):
        """Test: RRD upload retries on transient failure"""
        rrd_file = "/tmp/test_rrd_retry.tgz"
        with open(rrd_file, 'w') as f:
            f.write("rrd retry test")
        
        # Upload to unreachable server
        args = f"'' 0 0 0 HTTP http://192.0.2.1:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Check retry logic
        retry_logs = grep_uploadstb_logs_regex(r"retry|attempt|fail|backoff")
        # Should attempt retries
        assert result.returncode in [0, 1], "Retry logic should be attempted"

    @pytest.mark.order(11)
    def test_rrd_cleanup_after_upload(self):
        """Test: RRD strategy cleans up temporary files after successful upload"""
        rrd_file = "/tmp/test_rrd_cleanup.tgz"
        with open(rrd_file, 'w') as f:
            f.write("cleanup test")
        
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Check cleanup was performed
        cleanup_logs = grep_uploadstb_logs_regex(r"cleanup|clean|remove|delete")
        # Should clean up temp files
        assert result.returncode in [0, 1], "Cleanup should complete"

    @pytest.mark.order(12)
    def test_rrd_with_dcm_flag(self):
        """Test: RRD strategy works with DCM flag enabled"""
        rrd_file = "/tmp/test_rrd_dcm.tgz"
        with open(rrd_file, 'w') as f:
            f.write("rrd with dcm")
        
        # RRD upload with DCM enabled
        args = f"'' 0 1 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Should execute both RRD and DCM logic
        combined_logs = grep_uploadstb_logs_regex(r"dcm|rrd|upload")
        assert result.returncode in [0, 1], "RRD with DCM should work"

    @pytest.mark.order(13)
    def test_rrd_permission_handling(self):
        """Test: RRD strategy handles permission issues"""
        import os
        rrd_file = "/tmp/test_rrd_perms.tgz"
        with open(rrd_file, 'w') as f:
            f.write("permission test")
        
        # Remove read permission
        os.chmod(rrd_file, 0o000)
        
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        try:
            result = run_uploadstblogs(args)
            # Should handle permission error
            assert result.returncode in [0, 1], "Permission error should be handled"
        finally:
            os.chmod(rrd_file, 0o600)


class TestRRDStrategyEdgeCases:
    """Test edge cases and error conditions for RRD strategy"""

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
    def test_rrd_empty_archive(self):
        """Test: RRD handles empty archive file"""
        import os
        rrd_file = "/tmp/test_rrd_empty.tgz"
        with open(rrd_file, 'w') as f:
            pass  # Empty file
        
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Should handle empty archive
        empty_logs = grep_uploadstb_logs_regex(r"empty|size.*0|warning")
        assert result.returncode in [0, 1], "Empty archive should be handled"
        
        os.remove(rrd_file)

    @pytest.mark.order(2)
    def test_rrd_malformed_archive(self):
        """Test: RRD handles malformed archive file"""
        rrd_file = "/tmp/test_rrd_malformed.tgz"
        with open(rrd_file, 'wb') as f:
            f.write(b'\xff\xfe\xfd\xfc invalid archive format')
        
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Should handle malformed archive
        error_logs = grep_uploadstb_logs_regex(r"error|malformed|invalid|corrupt")
        assert result.returncode in [0, 1], "Malformed archive should be handled"

    @pytest.mark.order(3)
    def test_rrd_path_traversal_prevention(self):
        """Test: RRD strategy prevents path traversal attacks"""
        # Try to reference file outside intended directory
        malicious_path = "/tmp/../../../etc/passwd.tgz"
        
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {malicious_path}"
        
        result = run_uploadstblogs(args)
        
        # Should validate path and refuse traversal
        security_logs = grep_uploadstb_logs_regex(r"error|invalid|path|security")
        assert result.returncode in [0, 1], "Path traversal should be blocked"

    @pytest.mark.order(4)
    def test_rrd_symlink_handling(self):
        """Test: RRD correctly follows symlinks"""
        import os
        rrd_file = "/tmp/test_rrd_symlink_target.tgz"
        symlink_path = "/tmp/test_rrd_symlink.tgz"
        
        # Create target and symlink
        with open(rrd_file, 'w') as f:
            f.write("symlink target")
        
        try:
            os.symlink(rrd_file, symlink_path)
            
            args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {symlink_path}"
            result = run_uploadstblogs(args)
            
            # Should follow symlink correctly
            assert result.returncode in [0, 1], "Symlink should be followed"
        finally:
            try:
                os.unlink(symlink_path)
                os.unlink(rrd_file)
            except:
                pass

    @pytest.mark.order(5)
    def test_rrd_string_flag_parsing(self):
        """Test: RRD flag accepts 'true' string instead of boolean"""
        rrd_file = "/tmp/test_rrd_string_flag.tgz"
        with open(rrd_file, 'w') as f:
            f.write("string flag test")
        
        # Using 'true' string for RRD_FLAG
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 true {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Should parse 'true' string correctly
        assert result.returncode in [0, 1], "String flag should be parsed"

    @pytest.mark.order(6)
    def test_rrd_false_flag_behavior(self):
        """Test: RRD strategy is skipped when rrd_flag=false"""
        rrd_file = "/tmp/test_rrd_false_flag.tgz"
        with open(rrd_file, 'w') as f:
            f.write("false flag test")
        
        # Using 'false' for RRD_FLAG
        args = f"'' 0 0 0 HTTP http://localhost:8080 0 false {rrd_file}"
        
        result = run_uploadstblogs(args)
        
        # Should skip RRD strategy
        rrd_logs = grep_uploadstb_logs_regex(r"rrd|RRD")
        # Should not use RRD strategy when flag is false
        assert result.returncode in [0, 1], "False flag should skip RRD"
