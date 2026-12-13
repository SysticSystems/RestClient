#include <gtest/gtest.h>
#include "RestClientTestFixture.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <memory>
#include <string>

import Systic.System.Net.RestClient;

namespace Systic::System::Net::RestClient::Test {

using Systic::System::Net::RestClient::RestClient;
using Systic::System::Net::RestClient::Common::HeadersBag;
using Systic::System::Net::RestClient::Request::Url;
using Systic::System::Net::RestClient::Response::ErrorResponse;
using Systic::System::Net::RestClient::Response::Response;
using Systic::System::Net::RestClient::Response::ResponseBody;
using Systic::System::Net::RestClient::Response::ResponseBodyStatus;
using Systic::System::Net::RestClient::Response::ResponseHeadersBag;

namespace {
    Url makeLocalUrl(int port, const std::string& path = "", bool secure = false) {
        return Url("127.0.0.1", static_cast<std::uint16_t>(port), path, secure);
    }

    std::string toLower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    // Case-insensitive search, since header names/casing are not guaranteed on the wire.
    bool containsNoCase(const std::string& haystack, const std::string& needle) {
        return toLower(haystack).find(toLower(needle)) != std::string::npos;
    }
} // namespace

// ---------------------------------------------------------------------------
// Success paths
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a GET request with only a URL to /ping and verify 200 Ok status, non-error state, and response body from both Response and ResponseBody.
 */
TEST_F(RestClientTestFixture, GetWithUrlOnly) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/ping");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << "body: " << res->getBody() << " URL: " << url.toString();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), "pong");
    EXPECT_EQ(res->getResponseBody().getBody(), "pong");
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a GET request with URL and Accept header to /ping and verify 200 Ok status and expected body.
 */
TEST_F(RestClientTestFixture, GetWithUrlAndHeaders) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/ping");

    HeadersBag headers;
    headers.addHeader("Accept", "text/plain");

    const std::unique_ptr<Response> res = client.get(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), "pong");
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a GET request with query parameters and Accept header to /search and verify 200 status and echoed query fields in the body.
 */
TEST_F(RestClientTestFixture, GetWithUrlQueryParamsAndHeaders) {
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/search");
    url.addQueryParam("tag", "v2");
    url.addQueryParam("arch", "amd64");

    HeadersBag headers;
    headers.addHeader("Accept", "application/json");

    const std::unique_ptr<Response> res = client.get(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError());
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"tag\":\"v2\""), std::string::npos);
    EXPECT_NE(res->getBody().find("\"arch\":\"amd64\""), std::string::npos);
}

// ---------------------------------------------------------------------------
// Verifying what the client actually sent (via /echo)
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a GET request with custom headers to /echo and verify both custom header names and values reach the server on the wire.
 */
TEST_F(RestClientTestFixture, GetSendsCustomHeadersOnTheWire) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");

    HeadersBag headers;
    headers.addHeader("X-Custom-One", "alpha");
    headers.addHeader("X-Custom-Two", "beta");

    const std::unique_ptr<Response> res = client.get(url, headers);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_TRUE(containsNoCase(res->getBody(), "\"x-custom-one\":\"alpha\"")) << res->getBody();
    EXPECT_TRUE(containsNoCase(res->getBody(), "\"x-custom-two\":\"beta\"")) << res->getBody();
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a GET request with query parameters to /echo and verify GET method, target path, and query key-value pairs on the wire.
 */
TEST_F(RestClientTestFixture, GetSendsQueryParamsOnTheWire) {
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    url.addQueryParam("a", "1");
    url.addQueryParam("b", "two");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"method\":\"GET\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"path\":\"/echo\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"a\":\"1\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"b\":\"two\""), std::string::npos) << res->getBody();
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request with spaces and ampersands in query parameters to /search and verify special characters are encoded and decoded intact.
 */
TEST_F(RestClientTestFixture, GetEncodesSpecialCharsInQueryParams) {
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/search");
    url.addQueryParam("tag", "a b&c");
    url.addQueryParam("arch", "x86_64");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"tag\":\"a b&c\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"arch\":\"x86_64\""), std::string::npos) << res->getBody();
}

// ---------------------------------------------------------------------------
// Authentication / authorization
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call GET on a protected endpoint without an Authorization header and verify 403 maps to ErrorResponse with AccessDenied status.
 */
TEST_F(RestClientTestFixture, AuthMissingHeaderIsAccessDenied) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 403);
    EXPECT_NE(res->getBody().find("access_denied"), std::string::npos);
}

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call GET on a protected endpoint with an invalid Bearer token and verify 401 maps to ErrorResponse with AccessDenied status.
 */
TEST_F(RestClientTestFixture, AuthWrongTokenIsUnauthorized) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    HeadersBag headers;
    headers.addHeader("Authorization", "Bearer wrong-token");

    const std::unique_ptr<Response> res = client.get(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 401);
    EXPECT_NE(res->getBody().find("unauthorized"), std::string::npos);
}

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call GET on a protected endpoint with an empty Authorization header value and verify AccessDenied status with 401 or 403 code.
 */
TEST_F(RestClientTestFixture, AuthEmptyTokenIsUnauthorizedOrDenied) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    HeadersBag headers;
    headers.addHeader("Authorization", "");

    const std::unique_ptr<Response> res = client.get(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_TRUE(res->getStatusCode() == 401 || res->getStatusCode() == 403);
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Call GET on a protected endpoint with a valid token and verify 200 Ok status and authorized body.
 */
TEST_F(RestClientTestFixture, AuthValidTokenSucceeds) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    HeadersBag headers;
    headers.addHeader("Authorization", FakeReadHttpServer::kValidToken);

    const std::unique_ptr<Response> res = client.get(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("admin"), std::string::npos);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Call GET on a role-restricted endpoint with a lower-privilege user token and verify 403 maps to AccessDenied status.
 */
TEST_F(RestClientTestFixture, AuthInsufficientRoleIsForbidden) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/forbidden-role");

    HeadersBag headers;
    headers.addHeader("Authorization", FakeReadHttpServer::kUserToken);

    const std::unique_ptr<Response> res = client.get(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 403);
    EXPECT_NE(res->getBody().find("insufficient_role"), std::string::npos);
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Call GET on a role-restricted endpoint with an admin token and verify 200 response.
 */
TEST_F(RestClientTestFixture, AuthForbiddenRoleWithAdminTokenSucceeds) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/forbidden-role");

    HeadersBag headers;
    headers.addHeader("Authorization", FakeReadHttpServer::kValidToken);

    const std::unique_ptr<Response> res = client.get(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError());
    EXPECT_EQ(res->getStatusCode(), 200);
}

// ---------------------------------------------------------------------------
// Status code -> ResponseBodyStatus mapping
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request returning HTTP 400 and verify it is reported as an error with BadRequest status and expected body.
 */
TEST_F(RestClientTestFixture, GetReturnsBadRequestOn400) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/bad-request");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::BadRequest);
    EXPECT_EQ(res->getStatusCode(), 400);
    EXPECT_EQ(res->getBody(), "bad request payload");
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request returning HTTP 401 and verify it is reported as an error with AccessDenied status.
 */
TEST_F(RestClientTestFixture, GetReturnsAccessDeniedOn401) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/unauthorized");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 401);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request returning HTTP 403 and verify it is reported as an error with AccessDenied status.
 */
TEST_F(RestClientTestFixture, GetReturnsAccessDeniedOn403) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/forbidden");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 403);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request returning HTTP 404 and verify it is reported as an error with NotFound status and expected body.
 */
TEST_F(RestClientTestFixture, GetReturnsNotFoundOn404) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/not-found");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::NotFound);
    EXPECT_EQ(res->getStatusCode(), 404);
    EXPECT_EQ(res->getBody(), "missing resource");
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request to an unregistered route and verify HTTP 404 maps to NotFound status.
 */
TEST_F(RestClientTestFixture, GetReturnsNotFoundOnUnknownRoute) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/this/route/does/not/exist");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::NotFound);
    EXPECT_EQ(res->getStatusCode(), 404);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request returning HTTP 500 and verify it is reported as an error with ServerError status and expected body.
 */
TEST_F(RestClientTestFixture, GetReturnsServerErrorOn500) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/server-error");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::ServerError);
    EXPECT_EQ(res->getStatusCode(), 500);
    EXPECT_EQ(res->getBody(), "internal error");
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request to a route where the server handler throws and verify HTTP 500 maps to ServerError status.
 */
TEST_F(RestClientTestFixture, GetReturnsServerErrorWhenServerHandlerThrows) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/throws");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::ServerError);
    EXPECT_EQ(res->getStatusCode(), 500);
}

struct StatusCase {
    const char* path;
    int code;
    bool is5xx;
};

class RestClientStatusMappingTest
    : public RestClientTestFixture,
      public ::testing::WithParamInterface<StatusCase> {};

/**
 * @TestCaseKind edge case
 * @TestCase Senario Parameterized GET test across 4xx/5xx error endpoints verifying error flag, status code, non-empty body, and ServerError mapping for 5xx responses.
 */
TEST_P(RestClientStatusMappingTest, ErrorCodesAreReportedAsErrors) {
    const auto& tc = GetParam();
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), tc.path);

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError()) << tc.path;
    EXPECT_EQ(res->getStatusCode(), tc.code) << tc.path;
    EXPECT_NE(res->getStatus(), ResponseBodyStatus::Ok) << tc.path;
    EXPECT_FALSE(res->getBody().empty()) << tc.path;
    if (tc.is5xx) {
        EXPECT_EQ(res->getStatus(), ResponseBodyStatus::ServerError) << tc.path;
    }
}

INSTANTIATE_TEST_SUITE_P(
    OtherErrorCodes, RestClientStatusMappingTest,
    ::testing::Values(
        StatusCase{"/conflict", 409, false},
        StatusCase{"/gone", 410, false},
        StatusCase{"/unprocessable", 422, false},
        StatusCase{"/rate-limited", 429, false},
        StatusCase{"/bad-gateway", 502, true},
        StatusCase{"/unavailable", 503, true},
        StatusCase{"/gateway-timeout", 504, true}));

// ---------------------------------------------------------------------------
// Response headers
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request to /rate-limited and verify 429 error response exposes the Retry-After header value.
 */
TEST_F(RestClientTestFixture, RateLimitedResponseExposesRetryAfterHeader) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/rate-limited");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatusCode(), 429);
    const ResponseHeadersBag& respHeaders = res->getHeaders();
    EXPECT_TRUE(respHeaders.hasHeader("Retry-After"));
    EXPECT_EQ(respHeaders.getHeader("Retry-After"), "2");
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send an unauthorized GET request to /auth/protected and verify 401 response exposes a Bearer WWW-Authenticate header.
 */
TEST_F(RestClientTestFixture, UnauthorizedResponseExposesWwwAuthenticateHeader) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    HeadersBag headers;
    headers.addHeader("Authorization", "Bearer wrong-token");

    const std::unique_ptr<Response> res = client.get(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatusCode(), 401);
    const ResponseHeadersBag& respHeaders = res->getHeaders();
    EXPECT_TRUE(respHeaders.hasHeader("WWW-Authenticate"));
    EXPECT_NE(respHeaders.getHeader("WWW-Authenticate").find("Bearer"), std::string::npos);
}

// ---------------------------------------------------------------------------
// Body / content edge cases
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request returning HTTP 200 with no body and verify Ok status and empty body string.
 */
TEST_F(RestClientTestFixture, GetEmpty200HasEmptyBody) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/empty-200");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_TRUE(res->getBody().empty());
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request returning HTTP 204 No Content and verify it is not treated as an error and has an empty body.
 */
TEST_F(RestClientTestFixture, GetNoContent204IsNotAnError) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/no-content");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError());
    EXPECT_EQ(res->getStatusCode(), 204);
    EXPECT_TRUE(res->getBody().empty());
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request returning malformed JSON with HTTP 200 and verify the raw body is returned verbatim without JSON parsing failure.
 */
TEST_F(RestClientTestFixture, GetMalformedJsonBodyIsReturnedVerbatim) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/bad-json");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError());
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), "{\"a\": ");
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request where the response has a mismatched/unexpected Content-Type and verify the body is still returned intact.
 */
TEST_F(RestClientTestFixture, GetWrongContentTypeStillReturnsBody) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/wrong-content-type");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError());
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), "{\"a\":1}");
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request for a 256 KiB payload and verify full byte length and pattern markers are received intact.
 */
TEST_F(RestClientTestFixture, GetLargeBodyIsReceivedIntact) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/blob");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    ASSERT_FALSE(res->isError());
    const std::string body = res->getBody();
    ASSERT_EQ(body.size(), 256u * 1024u);
    for (std::size_t i = 0; i < body.size(); i += 1024) {
        ASSERT_EQ(body[i], static_cast<char>('0' + ((i / 1024) % 10))) << "at offset " << i;
    }
    EXPECT_EQ(body[1], 'A');
    EXPECT_EQ(body.back(), 'A');
}

// ---------------------------------------------------------------------------
// Redirects
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request to a redirect endpoint and verify either a followed 200 response or a 302 status is returned cleanly.
 */
TEST_F(RestClientTestFixture, GetRedirectIsFollowedOrReportedAs302) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/redirect");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    const int code = res->getStatusCode();
    EXPECT_TRUE(code == 200 || code == 302) << "code: " << code;
    if (code == 200) {
        EXPECT_EQ(res->getBody(), "pong");
    }
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request to a redirect loop endpoint and verify it terminates without hanging with Redirect status.
 */
TEST_F(RestClientTestFixture, GetRedirectLoopTerminates) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/redirect-loop");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError() || res->getStatusCode() == 302);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Redirect);
}

// ---------------------------------------------------------------------------
// Slow responses and transport failures
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a GET request to a delayed endpoint (200 ms) and verify it succeeds with 200 Ok and expected body.
 */
TEST_F(RestClientTestFixture, GetSlowResponseWithinTimeoutSucceeds) {
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/slow");
    url.addQueryParam("ms", "200");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError());
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), "late");
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request to an endpoint that truncates the response body and verify a non-Ok error status is returned.
 */
TEST_F(RestClientTestFixture, GetTruncatedBodyIsReportedAsError) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/truncated");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(res->getStatus(), ResponseBodyStatus::Ok);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request to an unused local port and verify UnreachableHost status and status code 0.
 */
TEST(RestClientGetErrorTest, GetFailsOnUnreachableHost) {
    const RestClient client;
    const Url url = makeLocalUrl(1, "/ping");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::UnreachableHost);
    EXPECT_EQ(res->getStatusCode(), 0);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Perform a successful GET request, stop the test server, and verify a subsequent GET fails with UnreachableHost and code 0.
 */
TEST_F(RestClientTestFixture, GetFailsAfterServerStops) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/ping");

    const std::unique_ptr<Response> before = client.get(url);
    ASSERT_NE(before, nullptr);
    ASSERT_FALSE(before->isError());

    fakeServer_.stop();

    const std::unique_ptr<Response> after = client.get(url);
    ASSERT_NE(after, nullptr);
    EXPECT_TRUE(after->isError());
    EXPECT_EQ(after->getStatus(), ResponseBodyStatus::UnreachableHost);
    EXPECT_EQ(after->getStatusCode(), 0);
}

// ---------------------------------------------------------------------------
// Weird / boundary occasions
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Construct a URL with an empty path and verify it normalizes to "/" and produces a valid transport response.
 */
TEST_F(RestClientTestFixture, GetEmptyPathNormalizesToRoot) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_EQ(url.getPath(), "/");
    EXPECT_NE(res->getStatusCode(), 0);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request with percent signs, plus signs, spaces, and key-value delimiters in query values and verify round-trip fidelity.
 */
TEST_F(RestClientTestFixture, GetUnicodeAndPercentEncodedQueryValuesRoundTrip) {
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    url.addQueryParam("q", "100% ready + space");
    url.addQueryParam("note", "k=v&x=y");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"q\":\"100% ready + space\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"note\":\"k=v&x=y\""), std::string::npos) << res->getBody();
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Add the same query parameter key twice with different values and verify the later value overwrites the earlier one cleanly.
 */
TEST_F(RestClientTestFixture, GetOverwritesDuplicateQueryParamKeyCleanly) {
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    url.addQueryParam("mode", "first");
    url.addQueryParam("mode", "second");

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"mode\":\"second\""), std::string::npos) << res->getBody();
    EXPECT_EQ(res->getBody().find("\"mode\":\"first\""), std::string::npos) << res->getBody();
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request containing a header with an empty string value and verify no crash and 200 response.
 */
TEST_F(RestClientTestFixture, GetWithEmptyHeaderValueDoesNotCrash) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/ping");

    HeadersBag headers;
    headers.addHeader("X-Empty-Header", "");

    const std::unique_ptr<Response> res = client.get(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError());
    EXPECT_EQ(res->getStatusCode(), 200);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a GET request to a slow endpoint (5000 ms) and verify error responses are not misclassified as Ok if it times out or fails.
 */
TEST_F(RestClientTestFixture, GetSlowResponseExceedingShortTimeoutFailsOrTimesOut) {
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/slow");
    url.addQueryParam("ms", "5000");

    // Adjust timeout expectation if RestClient exposes a configurable timeout on the client/transport.
    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    if (res->isError()) {
        EXPECT_NE(res->getStatus(), ResponseBodyStatus::Ok);
    }
}

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Send a GET request to an unresolvable hostname and verify UnreachableHost status and status code 0.
 */
TEST_F(RestClientTestFixture, GetOnUnresolvedHostnameFailsCleanly) {
    const RestClient client;
    const Url url("nonexistent.invalid.systic.local", static_cast<std::uint16_t>(fakeServer_.getPort()), "/ping", false);

    const std::unique_ptr<Response> res = client.get(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::UnreachableHost);
    EXPECT_EQ(res->getStatusCode(), 0);
}

// ---------------------------------------------------------------------------
// Retry behavior (/flaky)
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send sequential GET requests to /flaky configured to fail twice with 503 and verify recovery to 200 on the third request.
 */
TEST_F(RestClientTestFixture, GetFlakyEndpointFailsThenRecoversAcrossCalls) {
    fakeServer_.resetCounters();
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/flaky");
    url.addQueryParam("fail", "2");

    const std::unique_ptr<Response> first = client.get(url);
    ASSERT_NE(first, nullptr);
    EXPECT_TRUE(first->isError());
    EXPECT_EQ(first->getStatusCode(), 503);

    const std::unique_ptr<Response> second = client.get(url);
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(second->getStatusCode(), 503);

    const std::unique_ptr<Response> third = client.get(url);
    ASSERT_NE(third, nullptr);
    EXPECT_FALSE(third->isError());
    EXPECT_EQ(third->getStatusCode(), 200);
    EXPECT_EQ(third->getBody(), "finally");
    EXPECT_EQ(fakeServer_.requestCount(), 3);
}

// ---------------------------------------------------------------------------
// Client reuse
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Reuse a single RestClient instance across 200 Ok, 404 NotFound, and a subsequent 200 Ok request to verify clean state between calls.
 */
TEST_F(RestClientTestFixture, SameClientCanBeReusedAcrossDifferentOutcomes) {
    const RestClient client;

    const std::unique_ptr<Response> ok = client.get(makeLocalUrl(fakeServer_.getPort(), "/ping"));
    ASSERT_NE(ok, nullptr);
    EXPECT_EQ(ok->getStatus(), ResponseBodyStatus::Ok);

    const std::unique_ptr<Response> notFound = client.get(makeLocalUrl(fakeServer_.getPort(), "/not-found"));
    ASSERT_NE(notFound, nullptr);
    EXPECT_EQ(notFound->getStatus(), ResponseBodyStatus::NotFound);

    const std::unique_ptr<Response> okAgain = client.get(makeLocalUrl(fakeServer_.getPort(), "/ping"));
    ASSERT_NE(okAgain, nullptr);
    EXPECT_EQ(okAgain->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(okAgain->getBody(), "pong");
}

} // namespace Systic::System::Net::RestClient::Test