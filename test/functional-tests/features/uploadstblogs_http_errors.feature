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

Feature: uploadSTBLogs HTTP Errors and Recovery

  Background:
    Given the uploadSTBLogs test environment is initialized
    And uploadable log files are available

  @test_http_403_forbidden_error @http_403 @negative
  Scenario: Handle an HTTP 403 response
    When the upload endpoint returns HTTP 403
    Then the upload failure should be handled without a crash

  @test_http_403_terminal_failure @http_403 @negative
  Scenario: Do not retry a terminal HTTP 403 response
    When the upload endpoint returns HTTP 403
    Then the terminal failure policy should be applied

  @test_http_403_fallback_trigger @http_403 @fallback
  Scenario: Try the fallback path after HTTP 403
    When the direct upload endpoint returns HTTP 403
    Then the configured fallback path should be considered

  @test_http_500_server_error @http_500 @negative
  Scenario: Handle an HTTP 500 response
    When the upload endpoint returns HTTP 500
    Then the server error should be handled

  @test_http_500_retry_behavior @http_500 @retry
  Scenario: Retry a transient HTTP 500 response
    When the upload endpoint returns HTTP 500
    Then the transient error retry policy should be applied

  @test_http_timeout_handling @timeout @negative
  Scenario: Handle an upload connection timeout
    When the upload endpoint does not respond before the timeout
    Then the upload should terminate without hanging indefinitely

  @test_http_timeout_retry @timeout @retry
  Scenario: Apply retry policy after a timeout
    When an upload attempt times out
    Then the configured timeout retry policy should be applied

  @test_http_404_not_found @http_404 @negative
  Scenario: Handle an HTTP 404 response
    When the upload endpoint returns HTTP 404
    Then the not-found response should be handled as an upload failure

  @test_http_429_too_many_requests @http_429 @retry
  Scenario: Handle HTTP 429 rate limiting
    When the upload endpoint returns HTTP 429
    Then the rate-limit response should be handled by the retry policy

  @test_http_dns_resolution_failure @dns @negative
  Scenario: Handle endpoint DNS resolution failure
    When the upload endpoint hostname cannot be resolved
    Then the network failure should be handled without a crash

  @test_http_connection_reset @connection_reset @negative
  Scenario: Handle a reset upload connection
    When the upload connection is reset by the peer
    Then the connection failure should be handled

  @test_http_ssl_certificate_error @tls @negative
  Scenario: Handle an upload TLS certificate error
    When TLS certificate validation fails
    Then the upload should fail securely

  @test_http_block_marker_creation @block_marker
  Scenario: Record a block marker after repeated failures
    When the configured failure threshold is reached
    Then the appropriate upload path block marker should be created

  @test_http_block_marker_respects_timeout @block_marker
  Scenario: Respect the block marker timeout
    Given an upload path has an active block marker
    When another upload is requested before the marker expires
    Then the blocked path should remain unavailable

  @test_network_failure_skips_retry_delay @network_failure
  Scenario: Skip retry delay for an HTTP 000 network failure
    When the upload fails before an HTTP response is received
    Then fallback should be attempted without the normal path retry delay

  @test_max_retry_limit @retry
  Scenario: Stop retrying after the configured maximum
    Given every upload attempt fails
    When the maximum retry count is reached
    Then no additional retry should be started

  @test_recovery_after_server_comes_online @recovery
  Scenario: Recover when the upload server becomes available
    Given an upload attempt initially fails
    When the upload server becomes available for a later attempt
    Then the upload should be able to recover

  @test_partial_upload_resume @recovery
  Scenario: Handle a partial upload followed by a failure
    Given an upload is interrupted after partial progress
    When the upload operation is retried
    Then partial upload state should be handled safely

  @test_error_telemetry_reporting @telemetry
  Scenario: Report telemetry for upload errors
    When an upload fails with a transport or HTTP error
    Then the corresponding error telemetry should be reported
