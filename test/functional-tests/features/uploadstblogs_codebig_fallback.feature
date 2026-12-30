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

Feature: uploadSTBLogs CodeBig Fallback

  Background:
    Given the uploadSTBLogs test environment is initialized
    And uploadable log files are available

  @test_codebig_fallback_trigger_on_403 @fallback @http_403
  Scenario: Fall back to CodeBig after HTTP 403
    When the direct upload path returns HTTP 403
    Then the CodeBig fallback path should be attempted

  @test_codebig_fallback_not_triggered_on_success @fallback
  Scenario: Do not use CodeBig fallback after direct upload success
    Given the direct upload succeeds
    When the upload operation completes
    Then the CodeBig fallback path should not be used

  @test_codebig_proxy_path_selection @codebig @proxy
  Scenario: Select the configured CodeBig proxy path
    Given CodeBig access and proxy configuration are available
    When the upload path is selected
    Then the configured CodeBig path should be selected

  @test_codebig_https_support @codebig @tls
  Scenario: Use HTTPS for CodeBig upload
    Given the CodeBig endpoint uses HTTPS
    When the fallback upload is attempted
    Then the request should use the secure endpoint

  @test_codebig_archive_handling @codebig @archive
  Scenario: Upload the prepared archive through CodeBig
    Given an upload archive has been created
    When the CodeBig path is used
    Then the archive should be supplied to the upload operation

  @test_codebig_metadata_inclusion @codebig @metadata
  Scenario: Include metadata in the CodeBig request
    Given upload metadata is available
    When the CodeBig metadata request is prepared
    Then the request should include the configured metadata

  @test_codebig_retry_on_proxy_failure @codebig @proxy @retry
  Scenario: Apply retry behavior after proxy upload failure
    Given the CodeBig proxy upload fails
    When the retry policy handles the failure
    Then retries should follow the configured limit and delay

  @test_codebig_timeout_handling @codebig @timeout
  Scenario: Handle a CodeBig request timeout
    When the CodeBig endpoint does not respond before timeout
    Then the timeout should be handled without hanging indefinitely

  @test_codebig_block_marker_creation @codebig @block_marker
  Scenario: Create a CodeBig block marker after repeated failures
    Given CodeBig failures reach the configured threshold
    When the upload path state is updated
    Then a CodeBig block marker should be created

  @test_codebig_block_marker_timeout @codebig @block_marker
  Scenario: Respect CodeBig block marker timeout
    Given an active CodeBig block marker exists
    When another upload is requested before marker expiry
    Then CodeBig should remain blocked

  @test_codebig_direct_to_proxy_switch @codebig @fallback @proxy
  Scenario: Switch from direct upload to proxy
    Given the direct upload path fails
    And proxy fallback is configured
    When fallback is selected
    Then the upload should use the proxy path

  @test_codebig_with_dcm_flag @codebig @dcm
  Scenario: Use CodeBig fallback for a DCM-triggered upload
    Given the upload is DCM-triggered
    And direct upload fails
    When fallback is evaluated
    Then the DCM request should follow the configured CodeBig policy

  @test_codebig_large_file_handling @codebig @large_logs
  Scenario: Handle a large archive on CodeBig path
    Given a large upload archive is available
    When the CodeBig upload is attempted
    Then the large archive should be handled without a crash

  @test_codebig_concurrent_fallback @codebig @concurrency
  Scenario: Handle concurrent CodeBig fallback requests
    Given a CodeBig fallback is already in progress
    When another upload request arrives
    Then concurrent processing should be prevented safely

  @test_codebig_telemetry_reporting @codebig @telemetry
  Scenario: Report telemetry for CodeBig fallback
    When the CodeBig fallback succeeds or fails
    Then the corresponding upload telemetry should be reported

  @test_codebig_both_paths_fail @codebig @negative
  Scenario: Handle failure of both direct and CodeBig paths
    Given the direct upload path fails
    And the CodeBig path also fails
    When the upload operation completes
    Then the service should report an upload failure and clean up

  @test_codebig_access_denied @codebig @permissions @negative
  Scenario: Handle denied access to CodeBig service
    Given CodeBig access validation is denied
    When the upload path is selected
    Then CodeBig should not be selected as an available path

  @test_codebig_network_unavailable @codebig @network @negative
  Scenario: Handle unavailable network during CodeBig fallback
    Given the network is unavailable
    When CodeBig fallback is attempted
    Then the network error should be handled safely

  @test_codebig_proxy_config_missing @codebig @configuration @negative
  Scenario: Handle missing proxy configuration
    Given proxy fallback configuration is missing
    When direct upload fails
    Then proxy fallback should not be attempted with an invalid URL

  @test_codebig_certificate_validation @codebig @tls @negative
  Scenario: Handle CodeBig certificate validation failure
    Given CodeBig certificate validation fails
    When the fallback upload is attempted
    Then the secure upload should fail safely

  @test_codebig_proxy_redirect_following @codebig @proxy
  Scenario: Handle a redirect from the CodeBig proxy
    Given the CodeBig proxy returns a redirect response
    When the upload client processes the response
    Then redirect behavior should follow the configured policy
