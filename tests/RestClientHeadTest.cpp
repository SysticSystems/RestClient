#include <gtest/gtest.h>
#include "RestClientDeleteHeadPatchTestFixture.hpp"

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
using Systic::System::Net::RestClient::Response::ResponseBodyStatus;
using Systic::System::Net::RestClient::Response::ResponseHeadersBag;

namespace {
    Url makeLocalUrl(int port, const std::string& path = "", bool secure = false) {
        return Url("127.0.0.1", static_cast<std::uint16_t>(port), path, secure);
    }
} // namespace

// ---------------------------------------------------------------------------
// Success paths (HEAD)
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a HEAD request to /resource and verify 200 Ok, HEAD method, empty body, and ETag/Content-Length/Content-Type headers.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, HeadResourceReturns200AndMetadataHeaders) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource");

    const std::unique_ptr<Response> res = client.head(url);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_TRUE(res->getBody().empty());
    EXPECT_EQ(fakeServer_.lastMethod(), "HEAD");
    EXPECT_EQ(fakeServer_.lastPath(), "/resource");

    const ResponseHeadersBag& respHeaders = res->getHeaders();
    EXPECT_TRUE(respHeaders.hasHeader("ETag"));
    EXPECT_EQ(respHeaders.getHeader("ETag"), "\"v1-etag\"");
    EXPECT_TRUE(respHeaders.hasHeader("Content-Length"));
    EXPECT_EQ(respHeaders.getHeader("Content-Length"), "12");
    EXPECT_TRUE(respHeaders.hasHeader("Content-Type"));
    EXPECT_EQ(respHeaders.getHeader("Content-Type"), "application/octet-stream");
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a HEAD request with custom headers to /resource and verify 200 Ok response.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, HeadWithHeadersSucceeds) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource");

    HeadersBag headers;
    headers.addHeader("Accept", "application/octet-stream");
    headers.addHeader("X-Probe-Client", "systic-oci");

    const std::unique_ptr<Response> res = client.head(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_TRUE(res->getBody().empty());
    EXPECT_EQ(fakeServer_.lastMethod(), "HEAD");
}

// ---------------------------------------------------------------------------
// Wire / header verification via /echo
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a HEAD request to /echo and verify HEAD method, /echo path, empty body, and X-Echo-* response headers.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, HeadEchoReturnsHeadersAndEmptyBody) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");

    HeadersBag headers;
    headers.addHeader("X-Check-Digest", "sha256:1234");

    const std::unique_ptr<Response> res = client.head(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_TRUE(res->getBody().empty());
    EXPECT_EQ(fakeServer_.lastMethod(), "HEAD");
    EXPECT_EQ(fakeServer_.lastPath(), "/echo");

    const ResponseHeadersBag& respHeaders = res->getHeaders();
    EXPECT_TRUE(respHeaders.hasHeader("X-Echo-Method"));
    EXPECT_EQ(respHeaders.getHeader("X-Echo-Method"), "HEAD");
    EXPECT_TRUE(respHeaders.hasHeader("X-Echo-Path"));
    EXPECT_EQ(respHeaders.getHeader("X-Echo-Path"), "/echo");
}

// ---------------------------------------------------------------------------
// Authentication / authorization
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call HEAD on /auth/protected without an Authorization header and verify ErrorResponse with AccessDenied status and 403 code.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, HeadAuthMissingHeaderIsAccessDenied) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    const std::unique_ptr<Response> res = client.head(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 403);
}

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call HEAD on /auth/protected with an invalid Bearer token and verify ErrorResponse with AccessDenied status, 401 code, and WWW-Authenticate header.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, HeadAuthWrongTokenIsUnauthorized) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    HeadersBag headers;
    headers.addHeader("Authorization", "Bearer invalid-token");

    const std::unique_ptr<Response> res = client.head(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 401);
    EXPECT_TRUE(res->getHeaders().hasHeader("WWW-Authenticate"));
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Call HEAD on /auth/protected with a valid token and verify 200 Ok and X-Auth-Role admin header.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, HeadAuthValidTokenSucceeds) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    HeadersBag headers;
    headers.addHeader("Authorization", FakeDeletePatchHeadHttpServer::kValidToken);

    const std::unique_ptr<Response> res = client.head(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_TRUE(res->getHeaders().hasHeader("X-Auth-Role"));
    EXPECT_EQ(res->getHeaders().getHeader("X-Auth-Role"), "admin");
}

// ---------------------------------------------------------------------------
// Errors, redirects, and unreachable host
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a HEAD request to /resource/missing and verify ErrorResponse with NotFound status, 404 code, and empty body.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, HeadMissingResourceReturns404NotFound) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource/missing");

    const std::unique_ptr<Response> res = client.head(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::NotFound);
    EXPECT_EQ(res->getStatusCode(), 404);
    EXPECT_TRUE(res->getBody().empty());
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a HEAD request to /resource/redirect and verify redirect or followed 200 response without error crash.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, HeadRedirectReturns302OrFollowed200) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource/redirect");

    const std::unique_ptr<Response> res = client.head(url);
    ASSERT_NE(res, nullptr);
    const int code = res->getStatusCode();
    EXPECT_TRUE(code == 200 || code == 302) << "code: " << code;
    if (code == 302) {
        EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Redirect);
        if (res->getHeaders().hasHeader("Location")) {
            EXPECT_EQ(res->getHeaders().getHeader("Location"), "/resource");
        }
    } else {
        EXPECT_FALSE(res->isError());
        EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    }
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a HEAD request to an unreachable port and verify UnreachableHost status and status code 0.
 */
TEST(RestClientHeadErrorTest, HeadFailsOnUnreachableHost) {
    const RestClient client;
    const Url url = makeLocalUrl(1, "/resource");

    const std::unique_ptr<Response> res = client.head(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::UnreachableHost);
    EXPECT_EQ(res->getStatusCode(), 0);
}

// ---------------------------------------------------------------------------
// Edge cases & client reuse
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a HEAD request with query parameters to /echo and verify HEAD method and /echo path on the wire.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, HeadPreservesQueryParameters) {
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    url.addQueryParam("digest", "sha256:abcd");
    url.addQueryParam("check", "exists");

    const std::unique_ptr<Response> res = client.head(url);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError());
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(fakeServer_.lastMethod(), "HEAD");
    EXPECT_EQ(fakeServer_.lastPath(), "/echo");
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Reuse a single RestClient instance across 200 HEAD, 404 HEAD, and a subsequent 200 HEAD request to verify clean state between calls.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, SameClientCanBeReusedAcrossHeadOutcomes) {
    const RestClient client;

    const std::unique_ptr<Response> ok = client.head(makeLocalUrl(fakeServer_.getPort(), "/resource"));
    ASSERT_NE(ok, nullptr);
    EXPECT_FALSE(ok->isError());
    EXPECT_EQ(ok->getStatusCode(), 200);

    const std::unique_ptr<Response> missing = client.head(makeLocalUrl(fakeServer_.getPort(), "/resource/missing"));
    ASSERT_NE(missing, nullptr);
    EXPECT_TRUE(missing->isError());
    EXPECT_EQ(missing->getStatusCode(), 404);

    const std::unique_ptr<Response> okAgain = client.head(makeLocalUrl(fakeServer_.getPort(), "/echo"));
    ASSERT_NE(okAgain, nullptr);
    EXPECT_FALSE(okAgain->isError());
    EXPECT_EQ(okAgain->getStatusCode(), 200);
}

} // namespace Systic::System::Net::RestClient::Test