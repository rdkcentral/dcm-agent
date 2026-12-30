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

Feature: uploadSTBLogs DCM Strategy

  Background:
    Given the uploadSTBLogs test environment is initialized
    And DCM configuration is available

  @test_dcm_strategy_selection @dcm @strategy
  Scenario: Select the DCM strategy
    When an upload is triggered with DCM enabled
    Then the service should select the DCM strategy

  @test_dcm_archive_creation @dcm @archive
  Scenario: Create an archive for DCM upload
    Given eligible DCM log files are available
    When the DCM strategy reaches its archive phase
    Then an upload archive should be created

  @test_dcm_metadata_collection @dcm @metadata
  Scenario: Collect DCM upload metadata
    When the DCM strategy prepares an upload
    Then the configured DCM metadata should be included

  @test_dcm_upload_path_selection @dcm @upload
  Scenario: Select an upload path for DCM data
    When the DCM strategy reaches its upload phase
    Then an available upload path should be selected

  @test_dcm_scheduled_trigger @dcm @scheduled
  Scenario: Run DCM upload for a scheduled trigger
    Given a scheduled DCM upload is due
    When the upload is triggered
    Then the DCM strategy should process the scheduled request

  @test_dcm_no_lock_conflict @dcm @lock
  Scenario: Acquire the upload lock when no upload is active
    Given no other upload owns the lock
    When a DCM upload starts
    Then the DCM upload should acquire the lock

  @test_dcm_manual_trigger @dcm @manual
  Scenario: Process a manual DCM trigger
    Given a manual upload trigger is received
    When the DCM upload is started
    Then the request should be handled by the DCM strategy

  @test_dcm_cleanup_after_upload @dcm @cleanup
  Scenario: Clean temporary state after DCM upload
    When a DCM upload completes or fails
    Then temporary upload state should be cleaned up

  @test_dcm_with_https @dcm @tls
  Scenario: Use HTTPS for DCM upload
    Given the DCM endpoint uses HTTPS
    When the DCM strategy uploads an archive
    Then the request should use the configured secure endpoint

  @test_dcm_strategy_with_large_logs @dcm @large_logs
  Scenario: Process a DCM upload with large logs
    Given a large set of DCM logs is available
    When the DCM strategy prepares the upload
    Then the service should handle the log set without crashing

  @test_dcm_error_recovery @dcm @recovery
  Scenario: Recover from a DCM upload error
    Given a DCM upload operation encounters an error
    When the strategy handles the failure
    Then the service should clean up and return a handled result

  @test_dcm_concurrent_instance_handling @dcm @concurrency
  Scenario: Reject a concurrent DCM upload instance
    Given another upload instance holds the upload lock
    When a second DCM upload is triggered
    Then the second instance should not perform a concurrent upload

  @test_dcm_empty_log_directory @dcm @empty_logs
  Scenario: Handle an empty DCM log directory
    Given the DCM log directory contains no uploadable files
    When the DCM strategy is triggered
    Then the service should handle the empty collection gracefully

  @test_dcm_invalid_url @dcm @configuration @negative
  Scenario: Handle an invalid DCM upload URL
    Given the DCM upload URL is invalid
    When the DCM strategy attempts the upload
    Then the invalid endpoint should be handled as an upload failure

  @test_dcm_permission_denied @dcm @permissions @negative
  Scenario: Handle denied access to DCM logs
    Given access to the DCM log directory is denied
    When the DCM strategy collects logs
    Then the access failure should be handled safely

  @test_dcm_disk_space_error @dcm @storage @negative
  Scenario: Handle insufficient disk space
    Given there is insufficient disk space for the DCM archive
    When the DCM strategy creates an archive
    Then archive creation should fail safely

  @test_dcm_malformed_config @dcm @configuration @negative
  Scenario: Handle malformed DCM configuration
    Given the DCM configuration is malformed
    When the DCM strategy is triggered
    Then the configuration error should be handled without a crash
