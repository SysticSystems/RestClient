#include <gtest/gtest.h>
#include "RestClientDeleteHeadPatchTestFixture.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

import Systic.System.Net.RestClient;

namespace Systic::System::Net::RestClient::Test {

using Systic::System::Net::RestClient::ProgressCallback;
using Systic::System::Net::RestClient::RestClient;
using Systic::System::Net::RestClient::TransferProgress;
using Systic::System::Net::RestClient::Common::HeadersBag;
using Systic::System::Net::RestClient::Request::Url;
using Systic::System::Net::RestClient::Response::ErrorResponse;
using Systic::System::Net::RestClient::Response::Response;
using Systic::System::Net::RestClient::Response::ResponseBodyStatus;

namespace {
    Url makeLocalUrl(int port, const std::string& path = "", bool secure = false) {
        return Url("127.0.0.1", static_cast<std::uint16_t>(port), path, secure);
    }
} // namespace

// ---------------------------------------------------------------------------
// Success paths (DELETE)
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a DELETE request to /items/1 and verify 204 No Content is not treated as an error and records DELETE method.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteItemReturns204NoContent) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/items/1");

    const std::unique_ptr<Response> res = client.del(url);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 204);
    EXPECT_TRUE(res->getBody().empty());
    EXPECT_EQ(fakeServer_.lastMethod(), "DELETE");
    EXPECT_EQ(fakeServer_.lastPath(), "/items/1");
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a DELETE request with headers to /items/with-body and verify 200 Ok and echoed response body.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteWithHeadersReturns200AndDeletedEcho) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/items/with-body");

    HeadersBag headers;
    headers.addHeader("Content-Type", "application/x-www-form-urlencoded");

    const std::unique_ptr<Response> res = client.del(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), "deleted:");
    EXPECT_EQ(fakeServer_.lastMethod(), "DELETE");
    EXPECT_EQ(fakeServer_.lastContentType(), "application/x-www-form-urlencoded");
}

// ---------------------------------------------------------------------------
// Wire verification via /echo
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a DELETE request with headers to /echo and verify JSON method, path, content_type, body_size, and body fields.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteEchoesMethodPathAndHeaders) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");

    HeadersBag headers;
    headers.addHeader("Content-Type", "application/x-www-form-urlencoded");

    const std::unique_ptr<Response> res = client.del(url, headers);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"method\":\"DELETE\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"path\":\"/echo\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"content_type\":\"application/x-www-form-urlencoded\""), std::string::npos)
        << res->getBody();
    EXPECT_NE(res->getBody().find("\"body_size\":0"), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"body\":\"\""), std::string::npos) << res->getBody();
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a DELETE request with default arguments to /echo and verify DELETE method and zero-byte body on the wire.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteEchoesEmptyBodyByDefault) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");

    const std::unique_ptr<Response> res = client.del(url);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"method\":\"DELETE\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"body_size\":0"), std::string::npos) << res->getBody();
    EXPECT_TRUE(fakeServer_.lastBody().empty());
}

// ---------------------------------------------------------------------------
// Authentication / authorization
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call DELETE on /auth/protected without an Authorization header and verify ErrorResponse with AccessDenied status and 403 code.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteAuthMissingHeaderIsAccessDenied) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    const std::unique_ptr<Response> res = client.del(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 403);
}

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call DELETE on /auth/protected with an invalid Bearer token and verify ErrorResponse with AccessDenied status, 401 code, and WWW-Authenticate header.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteAuthWrongTokenIsUnauthorized) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    HeadersBag headers;
    headers.addHeader("Authorization", "Bearer invalid-token");

    const std::unique_ptr<Response> res = client.del(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 401);
    EXPECT_TRUE(res->getHeaders().hasHeader("WWW-Authenticate"));
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Call DELETE on /auth/protected with a valid token and verify 204 No Content response.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteAuthValidTokenSucceedsWith204) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");

    HeadersBag headers;
    headers.addHeader("Authorization", FakeDeletePatchHeadHttpServer::kValidToken);

    const std::unique_ptr<Response> res = client.del(url, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 204);
}

// ---------------------------------------------------------------------------
// Progress callback
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a DELETE request returning a non-empty response body with a ProgressCallback and strictly verify the callback fires, advances processedBytes monotonically, and matches the received body size.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteWithProgressCallbackSucceeds) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/items/with-body");

    std::atomic<int> calls{0};
    std::atomic<std::int64_t> lastProcessedBytes{-1};
    std::atomic<bool> monotonic{true};

    ProgressCallback onProgress = [&](const TransferProgress& progress) {
        ++calls;
        const std::int64_t prev = lastProcessedBytes.exchange(progress.processedBytes);
        if (prev != -1 && progress.processedBytes < prev) {
            monotonic.store(false);
        }
    };

    const std::unique_ptr<Response> res = client.del(url, HeadersBag{}, onProgress);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_GT(calls.load(), 0);
    EXPECT_TRUE(monotonic.load());
    EXPECT_GE(lastProcessedBytes.load(), 0);
    EXPECT_EQ(static_cast<std::size_t>(lastProcessedBytes.load()), res->getBody().size());
}

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call DELETE with a default-constructed empty ProgressCallback on a non-empty response route and verify no crash, 200 Ok status, and complete body.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteWithEmptyProgressCallbackDoesNotCrash) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/items/with-body");
    const ProgressCallback emptyCallback{};

    const std::unique_ptr<Response> res = client.del(url, HeadersBag{}, emptyCallback);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), "deleted:");
}

// ---------------------------------------------------------------------------
// Errors, custom 404 error handler, retries, and unreachable host
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a DELETE request to /items/missing and verify ErrorResponse with NotFound status, 404 code, and "not found" body.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteMissingItemReturns404NotFound) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/items/missing");

    const std::unique_ptr<Response> res = client.del(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::NotFound);
    EXPECT_EQ(res->getStatusCode(), 404);
    EXPECT_EQ(res->getBody(), "not found");
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a DELETE request to an unregistered /v2/... path and verify 404 NotFound along with the server error handler's OCI JSON payload.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteUnknownV2RouteReturns404AndOciErrorJson) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/v2/systic/oci/manifests/sha256:deadbeef");

    const std::unique_ptr<Response> res = client.del(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::NotFound);
    EXPECT_EQ(res->getStatusCode(), 404);
    EXPECT_NE(res->getBody().find("NAME_UNKNOWN"), std::string::npos) << res->getBody();
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a DELETE request to /throws and verify server exception maps to 500 with ServerError status.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteServerThrowsReturns500ServerError) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/throws");

    const std::unique_ptr<Response> res = client.del(url);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::ServerError);
    EXPECT_EQ(res->getStatusCode(), 500);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send sequential DELETE requests to /flaky with fail=2 and verify 503 on the first two attempts followed by 204 recovery on the third.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteFlakyEndpointRecoversWith204AcrossCalls) {
    fakeServer_.resetCounters();
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/flaky");
    url.addQueryParam("fail", "2");

    const std::unique_ptr<Response> first = client.del(url);
    ASSERT_NE(first, nullptr);
    EXPECT_TRUE(first->isError());
    EXPECT_EQ(first->getStatusCode(), 503);

    const std::unique_ptr<Response> second = client.del(url);
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(second->getStatusCode(), 503);

    const std::unique_ptr<Response> third = client.del(url);
    ASSERT_NE(third, nullptr);
    EXPECT_FALSE(third->isError()) << third->getBody();
    EXPECT_EQ(third->getStatusCode(), 204);
    EXPECT_EQ(fakeServer_.requestCount(), 3);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a DELETE request to an unreachable port and verify UnreachableHost status and status code 0.
 */
TEST(RestClientDeleteErrorTest, DeleteFailsOnUnreachableHost) {
    const RestClient client;
    const Url url = makeLocalUrl(1, "/items/1");

    const std::unique_ptr<Response> res = client.del(url);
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
 * @TestCase Senario Send a DELETE request with query parameters to /echo and verify DELETE method and /echo path on the wire.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, DeleteWithQueryParamsReachesEcho) {
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    url.addQueryParam("force", "true");
    url.addQueryParam("tag", "latest");

    const std::unique_ptr<Response> res = client.del(url);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"method\":\"DELETE\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"path\":\"/echo\""), std::string::npos) << res->getBody();
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Reuse a single RestClient instance across 204 DELETE, 404 DELETE, and 200 DELETE with headers to verify clean state across calls.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, SameClientCanBeReusedAcrossDeleteOutcomes) {
    const RestClient client;

    const std::unique_ptr<Response> deleted = client.del(makeLocalUrl(fakeServer_.getPort(), "/items/1"));
    ASSERT_NE(deleted, nullptr);
    EXPECT_FALSE(deleted->isError());
    EXPECT_EQ(deleted->getStatusCode(), 204);

    const std::unique_ptr<Response> missing = client.del(makeLocalUrl(fakeServer_.getPort(), "/items/missing"));
    ASSERT_NE(missing, nullptr);
    EXPECT_TRUE(missing->isError());
    EXPECT_EQ(missing->getStatusCode(), 404);

    HeadersBag headers;
    headers.addHeader("X-Cleanup-Id", "7");
    const std::unique_ptr<Response> withHeaders =
        client.del(makeLocalUrl(fakeServer_.getPort(), "/items/with-body"), headers);
    ASSERT_NE(withHeaders, nullptr);
    EXPECT_FALSE(withHeaders->isError());
    EXPECT_EQ(withHeaders->getStatusCode(), 200);
    EXPECT_EQ(withHeaders->getBody(), "deleted:");
}

} // namespace Systic::System::Net::RestClient::Test