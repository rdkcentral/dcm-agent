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

Feature: uploadSTBLogs On-Demand Strategy

  Background:
    Given the uploadSTBLogs test environment is initialized

  @test_ondemand_strategy_selection @ondemand @strategy
  Scenario: Select the on-demand strategy
    When an on-demand upload is triggered
    Then the service should select the on-demand strategy

  @test_ondemand_string_trigger_parsing @ondemand @trigger
  Scenario: Parse the on-demand string trigger
    Given the trigger argument is the on-demand string
    When command-line arguments are parsed
    Then the trigger should be identified as on-demand

  @test_ondemand_immediate_execution @ondemand
  Scenario: Execute an on-demand upload immediately
    When an on-demand upload is triggered
    Then upload processing should start without waiting for a schedule

  @test_ondemand_no_cron_wait @ondemand @schedule
  Scenario: Do not wait for cron schedule
    Given an on-demand trigger is received
    When the upload starts
    Then cron scheduling should not delay the operation

  @test_ondemand_archive_creation @ondemand @archive
  Scenario: Create an archive for on-demand upload
    Given uploadable logs are available
    When the on-demand strategy prepares the upload
    Then an upload archive should be created

  @test_ondemand_concurrent_requests @ondemand @concurrency
  Scenario: Handle concurrent on-demand requests
    Given an on-demand upload is already running
    When a second on-demand request arrives
    Then the active-upload lock should prevent conflicting work

  @test_ondemand_with_dcm_flag @ondemand @dcm
  Scenario: Process on-demand upload with DCM flag enabled
    Given the DCM flag is enabled
    When an on-demand upload is triggered
    Then the service should apply the on-demand DCM policy

  @test_ondemand_upload_path @ondemand @upload
  Scenario: Select an upload path for on-demand logs
    When the on-demand strategy reaches its upload phase
    Then an available upload path should be selected

  @test_ondemand_with_https @ondemand @tls
  Scenario: Use HTTPS for on-demand upload
    Given the configured endpoint uses HTTPS
    When the on-demand upload is attempted
    Then the request should use the secure endpoint

  @test_ondemand_cleanup_after_upload @ondemand @cleanup
  Scenario: Clean up after on-demand upload
    When an on-demand upload completes or fails
    Then temporary upload data should be cleaned up

  @test_ondemand_with_lock_collision @ondemand @lock @negative
  Scenario: Reject an on-demand upload when the lock is held
    Given another upload process holds the upload lock
    When an on-demand request arrives
    Then the new request should not run concurrently

  @test_ondemand_timeout_handling @ondemand @timeout
  Scenario: Handle an on-demand upload timeout
    When the on-demand upload endpoint does not respond before timeout
    Then the operation should terminate without hanging indefinitely

  @test_ondemand_with_large_logs @ondemand @large_logs
  Scenario: Handle a large on-demand log collection
    Given a large set of uploadable logs is available
    When the on-demand strategy prepares the upload
    Then the service should handle the collection without crashing

  @test_ondemand_retry_on_failure @ondemand @retry
  Scenario: Apply retry policy to on-demand upload failure
    Given an on-demand upload attempt fails
    When the retry policy is applied
    Then retries should follow the configured limit

  @test_ondemand_idempotence @ondemand
  Scenario: Handle repeated on-demand requests consistently
    Given an on-demand request has already been processed
    When the same request is received again
    Then repeated processing should follow the idempotence policy

  @test_ondemand_empty_log_directory @ondemand @empty_logs
  Scenario: Handle on-demand request with no logs
    Given the log directory contains no uploadable files
    When an on-demand upload is triggered
    Then the service should complete gracefully without uploading

  @test_ondemand_invalid_server_url @ondemand @configuration @negative
  Scenario: Handle an invalid on-demand server URL
    Given the configured upload URL is invalid
    When an on-demand upload is attempted
    Then the URL error should be handled safely

  @test_ondemand_permission_denied @ondemand @permissions @negative
  Scenario: Handle denied access to on-demand logs
    Given access to the log directory is denied
    When the on-demand strategy collects logs
    Then the access failure should be handled safely

  @test_ondemand_numeric_trigger_parsing @ondemand @trigger
  Scenario: Parse the numeric on-demand trigger
    Given the trigger argument is the numeric on-demand value
    When command-line arguments are parsed
    Then the trigger should be identified as on-demand

  @test_ondemand_mdns_resolution @ondemand @network
  Scenario: Handle upload endpoint name resolution
    Given the on-demand endpoint uses a hostname
    When the upload client resolves the endpoint
    Then resolution success or failure should be handled safely

  @test_ondemand_symlink_handling @ondemand @filesystem
  Scenario: Handle symbolic links in the on-demand log directory
    Given the log directory contains a symbolic link
    When logs are collected for on-demand upload
    Then the symbolic link should be handled according to file collection policy
