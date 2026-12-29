####################################################################################
# If not stated otherwise in this file or this component's LICENSE file
# following copyright and licenses apply:
#
# Copyright 2026 RDK Management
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

Feature: uploadSTBLogs RRD Strategy

  Background:
    Given the uploadSTBLogs test environment is initialized

  @test_rrd_strategy_selection @rrd @strategy
  Scenario: Select RRD strategy when the RRD flag is enabled
    Given an RRD archive exists
    When upload is triggered with the RRD flag enabled
    Then the request should be processed as an RRD upload

  @test_rrd_archive_path_verification @rrd @archive
  Scenario: Verify the RRD archive path
    Given an RRD archive exists at the configured path
    When an RRD upload is triggered
    Then the service should process the configured archive path

  @test_rrd_missing_archive_error @rrd @archive @negative
  Scenario: Handle a missing RRD archive
    Given the configured RRD archive does not exist
    When an RRD upload is triggered
    Then the missing archive should be handled as an error

  @test_rrd_upload_path_selection @rrd @upload
  Scenario: Select the RRD upload endpoint
    Given an RRD archive exists
    And an HTTP upload endpoint is configured
    When the RRD upload is started
    Then the configured endpoint should be used

  @test_rrd_https_support @rrd @tls
  Scenario: Upload an RRD archive over HTTPS
    Given an RRD archive exists
    And an HTTPS endpoint is configured
    When the RRD upload is started
    Then the request should use the secure endpoint

  @test_rrd_metadata_inclusion @rrd @metadata
  Scenario: Include device metadata in the RRD upload
    Given an RRD archive and device metadata are available
    When the RRD upload request is prepared
    Then the configured metadata should be included

  @test_rrd_compression_handling @rrd @compression
  Scenario: Handle a compressed RRD archive
    Given the RRD archive is gzip-compressed
    When the RRD upload is triggered
    Then the compressed archive should be handled

  @test_rrd_large_archive @rrd @large_archive
  Scenario: Handle a large RRD archive
    Given the RRD archive is large
    When the upload is triggered
    Then the service should process it without crashing

  @test_rrd_concurrent_upload @rrd @concurrency
  Scenario: Prevent conflicting concurrent RRD uploads
    Given one RRD upload is in progress
    When a second RRD upload is started
    Then concurrent upload handling should preserve service stability

  @test_rrd_retry_on_failure @rrd @retry
  Scenario: Apply retry handling to an RRD upload failure
    Given the RRD upload endpoint is unreachable
    When the RRD upload is attempted
    Then the configured retry policy should be applied

  @test_rrd_cleanup_after_upload @rrd @cleanup
  Scenario: Clean temporary state after an RRD upload
    Given an RRD upload has been attempted
    When upload processing completes
    Then temporary upload resources should be cleaned up

  @test_rrd_with_dcm_flag @rrd @dcm
  Scenario: Process RRD upload with DCM enabled
    Given the DCM flag is enabled
    And an RRD archive exists
    When upload is triggered with the RRD flag enabled
    Then the RRD upload should follow the configured DCM behavior

  @test_rrd_permission_handling @rrd @permissions @negative
  Scenario: Handle an unreadable RRD archive
    Given read permission for the RRD archive is removed
    When the RRD upload is triggered
    Then the permission failure should be handled safely

  @test_rrd_empty_archive @rrd @archive @negative
  Scenario: Handle an empty RRD archive
    Given the RRD archive exists but is empty
    When the RRD upload is triggered
    Then the empty archive should be handled safely

  @test_rrd_malformed_archive @rrd @archive @negative
  Scenario: Handle a malformed RRD archive
    Given the RRD archive contains invalid data
    When the RRD upload is triggered
    Then the malformed archive should be handled safely

  @test_rrd_path_traversal_prevention @rrd @security @negative
  Scenario: Reject an RRD path that traverses outside the allowed location
    Given the configured archive path contains traversal components
    When the RRD upload is triggered
    Then the path should be validated before use

  @test_rrd_symlink_handling @rrd @filesystem
  Scenario: Handle an RRD archive referenced through a symbolic link
    Given a symbolic link points to an RRD archive
    When the linked archive path is provided
    Then the symbolic link should be handled according to archive policy

  @test_rrd_string_flag_parsing @rrd @configuration
  Scenario: Parse the string value true for the RRD flag
    Given the RRD flag is supplied as the string true
    When command-line arguments are parsed
    Then the RRD flag should be enabled

  @test_rrd_false_flag_behavior @rrd @configuration
  Scenario: Skip RRD strategy when the RRD flag is false
    Given the RRD flag is supplied as false
    When upload is triggered
    Then the RRD strategy should not be selected
