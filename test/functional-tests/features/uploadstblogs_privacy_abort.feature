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

Feature: uploadSTBLogs Privacy Enforcement and Abort

  Background:
    Given the uploadSTBLogs test environment is initialized
    And source log files are available

  @test_privacy_mode_detection @privacy
  Scenario: Detect the configured privacy mode
    When an upload request reads the privacy setting
    Then the service should determine whether sharing is permitted

  @test_privacy_abort_on_enabled @privacy @abort
  Scenario: Abort upload when privacy mode disallows sharing
    Given privacy mode is set to DO_NOT_SHARE
    When an upload request is triggered
    Then the upload should be aborted before transmission

  @test_privacy_no_logs_uploaded @privacy @negative
  Scenario: Do not transmit logs when sharing is disabled
    Given privacy mode is set to DO_NOT_SHARE
    When an upload request is triggered
    Then no log data should be uploaded

  @test_privacy_archive_cleanup @privacy @cleanup
  Scenario: Clean up temporary archive data after privacy abort
    Given privacy mode is set to DO_NOT_SHARE
    When an upload request is aborted
    Then temporary archive data should be cleaned up

  @test_privacy_rfc_attribute @privacy @rfc
  Scenario: Respect the privacy RFC attribute
    Given the privacy RFC attribute is available
    When an upload request reads the attribute
    Then the configured privacy value should control sharing

  @test_privacy_mediaclient_integration @privacy @mediaclient
  Scenario: Apply privacy policy on a mediaclient device
    Given the device type is mediaclient
    And privacy mode is set to DO_NOT_SHARE
    When an upload request is triggered
    Then the upload should be aborted

  @test_privacy_no_device_info_logged @privacy @data_protection
  Scenario: Avoid logging device information during privacy abort
    Given privacy mode is set to DO_NOT_SHARE
    When the upload is aborted
    Then sensitive device information should not be logged

  @test_privacy_no_logs_logged @privacy @data_protection
  Scenario: Avoid logging log contents during privacy abort
    Given privacy mode is set to DO_NOT_SHARE
    When the upload is aborted
    Then source log contents should not be written to service logs

  @test_privacy_transitional_mode @privacy
  Scenario: Handle a transitional privacy value
    Given the privacy setting has a transitional or noncanonical value
    When an upload request evaluates sharing permission
    Then the service should apply its defined safe privacy behavior

  @test_privacy_dcm_flag_interaction @privacy @dcm
  Scenario: Enforce privacy policy for a DCM-triggered upload
    Given privacy mode is set to DO_NOT_SHARE
    And the upload is DCM-triggered
    When the upload request is processed
    Then the upload should be aborted

  @test_abort_before_archive_creation @privacy @abort
  Scenario: Abort before creating an archive
    Given privacy mode is set to DO_NOT_SHARE
    When an upload request is processed
    Then no upload archive should be created

  @test_abort_before_upload_attempt @privacy @abort
  Scenario: Abort before attempting network upload
    Given privacy mode is set to DO_NOT_SHARE
    When an upload request is processed
    Then no network upload attempt should be made

  @test_abort_telemetry_reporting @privacy @telemetry
  Scenario: Report the privacy-abort outcome
    Given privacy mode is set to DO_NOT_SHARE
    When the upload is aborted
    Then privacy-abort telemetry should be reported

  @test_abort_silent_completion @privacy
  Scenario: Complete privacy abort without an upload error
    Given privacy mode is set to DO_NOT_SHARE
    When an upload request is processed
    Then the abort should complete without treating it as a crash

  @test_abort_lock_file_cleanup @privacy @lock
  Scenario: Release the upload lock after privacy abort
    Given privacy mode is set to DO_NOT_SHARE
    When an upload request is aborted
    Then another process should be able to acquire the upload lock

  @test_concurrent_privacy_abort @privacy @concurrency
  Scenario: Handle concurrent requests during privacy abort
    Given privacy mode is set to DO_NOT_SHARE
    When concurrent upload requests arrive
    Then the lock should prevent conflicting upload work
    And the service should remain stable

  @test_abort_does_not_delete_original_logs @privacy @data_protection
  Scenario: Preserve original logs after abort
    Given privacy mode is set to DO_NOT_SHARE
    When the upload is aborted
    Then the original source logs should remain intact

  @test_privacy_flag_missing @privacy @configuration
  Scenario: Handle a missing privacy flag
    Given the privacy flag is missing
    When an upload request evaluates sharing permission
    Then the configured missing-value policy should be applied

  @test_privacy_flag_malformed @privacy @configuration
  Scenario: Handle a malformed privacy flag
    Given the privacy flag contains a malformed value
    When an upload request evaluates sharing permission
    Then the malformed value should be handled safely

  @test_privacy_rfc_unavailable @privacy @rfc
  Scenario: Handle an unavailable privacy RFC service
    Given the privacy RFC service is unavailable
    When an upload request evaluates sharing permission
    Then the service should apply its defined fallback policy

  @test_privacy_permission_denied @privacy @permissions
  Scenario: Handle denied access to privacy configuration
    Given access to the privacy configuration is denied
    When an upload request evaluates sharing permission
    Then the access failure should be handled safely

  @test_privacy_emergency_abort @privacy @abort
  Scenario: Abort an in-progress operation when privacy requires it
    Given privacy mode changes to DO_NOT_SHARE before upload
    When the service checks privacy permission
    Then upload processing should abort before transmission
