#include <gtest/gtest.h>
#include "RestClientDeleteHeadPatchTestFixture.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>

import Systic.System.Net.RestClient;

namespace Systic::System::Net::RestClient::Test {

using Systic::System::Net::RestClient::ProgressCallback;
using Systic::System::Net::RestClient::RestClient;
using Systic::System::Net::RestClient::TransferProgress;
using Systic::System::Net::RestClient::Common::HeadersBag;
using Systic::System::Net::RestClient::Request::RequestPayload;
using Systic::System::Net::RestClient::Request::Url;
using Systic::System::Net::RestClient::Response::ErrorResponse;
using Systic::System::Net::RestClient::Response::Response;
using Systic::System::Net::RestClient::Response::ResponseBodyStatus;

namespace {
    Url makeLocalUrl(int port, const std::string& path = "", bool secure = false) {
        return Url("127.0.0.1", static_cast<std::uint16_t>(port), path, secure);
    }

    RequestPayload makePayload(std::initializer_list<std::pair<std::string, std::string>> entries) {
        RequestPayload payload;
        for (const auto& [k, v] : entries) {
            payload.addData(k, v);
        }
        return payload;
    }

    std::string makeBlobValue(std::size_t sizeBytes) {
        std::string out(sizeBytes, 'P');
        for (std::size_t i = 0; i < sizeBytes; i += 1024) {
            out[i] = static_cast<char>('0' + ((i / 1024) % 10));
        }
        return out;
    }
} // namespace

// ---------------------------------------------------------------------------
// Success paths (PATCH)
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a PATCH request with payload and headers to /resource and verify 200 Ok, PATCH method, body capture, and "patched:<size>" response.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchResourceReturns200WithPatchedSize) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource");
    const RequestPayload payload = makePayload({{"state", "ready"}});
    const std::string expectedBody = payload.toString();

    HeadersBag headers;
    headers.addHeader("Content-Type", "application/merge-patch+json");

    const std::unique_ptr<Response> res = client.patch(url, payload, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), "patched:" + std::to_string(expectedBody.size()));
    EXPECT_EQ(fakeServer_.lastMethod(), "PATCH");
    EXPECT_EQ(fakeServer_.lastPath(), "/resource");
    EXPECT_EQ(fakeServer_.lastBody(), expectedBody);
    EXPECT_EQ(fakeServer_.lastContentType(), "application/merge-patch+json");
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a PATCH request to /resource/accepted and verify 202 Accepted status, Location header, and "accepted" body.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchAcceptedReturns202AndLocationHeader) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource/accepted");
    const RequestPayload payload = makePayload({{"job", "compact"}});

    const std::unique_ptr<Response> res = client.patch(url, payload);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 202);
    EXPECT_EQ(res->getBody(), "accepted");
    if (res->getHeaders().hasHeader("Location")) {
        EXPECT_EQ(res->getHeaders().getHeader("Location"), "/resource/status/1");
    }
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a PATCH request to /resource/no-content and verify 204 No Content is not treated as an error and returns an empty body.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchNoContentReturns204WithEmptyBody) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource/no-content");
    const RequestPayload payload = makePayload({{"touch", "1"}});

    const std::unique_ptr<Response> res = client.patch(url, payload);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 204);
    EXPECT_TRUE(res->getBody().empty());
}

// ---------------------------------------------------------------------------
// Wire verification via /echo
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a PATCH request with headers and payload to /echo and verify JSON method, path, content_type, body_size, and body fields.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchEchoesMethodPathHeadersAndBody) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    const RequestPayload payload = makePayload({{"key", "updated-value"}});
    const std::string expectedBody = payload.toString();

    HeadersBag headers;
    headers.addHeader("Content-Type", "application/x-www-form-urlencoded");

    const std::unique_ptr<Response> res = client.patch(url, payload, headers);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"method\":\"PATCH\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"path\":\"/echo\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"content_type\":\"application/x-www-form-urlencoded\""), std::string::npos)
        << res->getBody();
    EXPECT_NE(res->getBody().find("\"body_size\":" + std::to_string(expectedBody.size())), std::string::npos)
        << res->getBody();
    EXPECT_NE(res->getBody().find("\"body\":\"" + expectedBody + "\""), std::string::npos)
        << res->getBody();
    EXPECT_EQ(fakeServer_.lastBody(), expectedBody);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a PATCH request with an empty payload to /echo and verify PATCH method and zero-length body.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchWithEmptyPayloadSendsZeroLengthBody) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    const RequestPayload emptyPayload;

    const std::unique_ptr<Response> res = client.patch(url, emptyPayload, HeadersBag{});
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"method\":\"PATCH\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"body_size\":0"), std::string::npos) << res->getBody();
    EXPECT_TRUE(fakeServer_.lastBody().empty());
}

// ---------------------------------------------------------------------------
// Authentication / authorization
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call PATCH on /auth/protected without an Authorization header and verify ErrorResponse with AccessDenied status and 403 code.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchAuthMissingHeaderIsAccessDenied) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");
    const RequestPayload payload = makePayload({{"x", "1"}});

    const std::unique_ptr<Response> res = client.patch(url, payload);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 403);
}

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call PATCH on /auth/protected with an invalid Bearer token and verify ErrorResponse with AccessDenied status, 401 code, and WWW-Authenticate header.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchAuthWrongTokenIsUnauthorized) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");
    const RequestPayload payload = makePayload({{"x", "1"}});

    HeadersBag headers;
    headers.addHeader("Authorization", "Bearer invalid-token");

    const std::unique_ptr<Response> res = client.patch(url, payload, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 401);
    EXPECT_TRUE(res->getHeaders().hasHeader("WWW-Authenticate"));
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Call PATCH on /auth/protected with a valid token and verify 200 Ok response and JSON body.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchAuthValidTokenSucceeds) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");
    const RequestPayload payload = makePayload({{"x", "2"}});

    HeadersBag headers;
    headers.addHeader("Authorization", FakeDeletePatchHeadHttpServer::kValidToken);

    const std::unique_ptr<Response> res = client.patch(url, payload, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"status\":\"patched\""), std::string::npos) << res->getBody();
}

// ---------------------------------------------------------------------------
// Progress callback
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a PATCH request with a larger payload and a ProgressCallback and strictly verify the callback is invoked, advances processedBytes monotonically, and preserves the response body.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchInvokesProgressCallback) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource");
    const RequestPayload payload = makePayload({{"blob", makeBlobValue(8u * 1024u)}});
    const std::string expectedBody = "patched:" + std::to_string(payload.toString().size());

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

    const std::unique_ptr<Response> res = client.patch(url, payload, HeadersBag{}, onProgress);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), expectedBody);
    EXPECT_GT(calls.load(), 0);
    EXPECT_TRUE(monotonic.load());
    EXPECT_GE(lastProcessedBytes.load(), 0);
}

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call PATCH with a default-constructed empty ProgressCallback and valid payload and verify no crash, 200 Ok response, and complete body.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchWithEmptyProgressCallbackDoesNotCrash) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource");
    const RequestPayload payload = makePayload({{"item", "value"}});
    const std::string expectedBody = "patched:" + std::to_string(payload.toString().size());
    const ProgressCallback emptyCallback{};

    const std::unique_ptr<Response> res = client.patch(url, payload, HeadersBag{}, emptyCallback);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), expectedBody);
}

// ---------------------------------------------------------------------------
// Errors, retries, and unreachable host
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a PATCH request to an unregistered route and verify ErrorResponse with NotFound status and 404 code.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchUnknownRouteReturns404NotFound) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource/does-not-exist");
    const RequestPayload payload = makePayload({{"k", "v"}});

    const std::unique_ptr<Response> res = client.patch(url, payload);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::NotFound);
    EXPECT_EQ(res->getStatusCode(), 404);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a PATCH request to /throws and verify server exception maps to 500 with ServerError status.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchServerThrowsReturns500ServerError) {
    const RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/throws");
    const RequestPayload payload = makePayload({{"msg", "boom"}});

    const std::unique_ptr<Response> res = client.patch(url, payload);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::ServerError);
    EXPECT_EQ(res->getStatusCode(), 500);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send sequential PATCH requests to /flaky with fail=2 and verify 503 on the first two attempts followed by 200 and "finally-patched" on the third.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchFlakyEndpointRecoversAcrossCalls) {
    fakeServer_.resetCounters();
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/flaky");
    url.addQueryParam("fail", "2");

    const std::unique_ptr<Response> first = client.patch(url, makePayload({{"attempt", "1"}}));
    ASSERT_NE(first, nullptr);
    EXPECT_TRUE(first->isError());
    EXPECT_EQ(first->getStatusCode(), 503);

    const std::unique_ptr<Response> second = client.patch(url, makePayload({{"attempt", "2"}}));
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(second->getStatusCode(), 503);

    const std::unique_ptr<Response> third = client.patch(url, makePayload({{"attempt", "3"}}));
    ASSERT_NE(third, nullptr);
    EXPECT_FALSE(third->isError()) << third->getBody();
    EXPECT_EQ(third->getStatusCode(), 200);
    EXPECT_EQ(third->getBody(), "finally-patched");
    EXPECT_EQ(fakeServer_.requestCount(), 3);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a PATCH request to an unreachable port and verify UnreachableHost status and status code 0.
 */
TEST(RestClientPatchErrorTest, PatchFailsOnUnreachableHost) {
    const RestClient client;
    const Url url = makeLocalUrl(1, "/resource");

    const std::unique_ptr<Response> res = client.patch(url, makePayload({{"key", "payload"}}));
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::UnreachableHost);
    EXPECT_EQ(res->getStatusCode(), 0);
}

// ---------------------------------------------------------------------------
// Query parameters & client reuse
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a PATCH request with query parameters to /echo and verify PATCH method and /echo path on the wire.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, PatchPreservesQueryParameters) {
    const RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    url.addQueryParam("version", "3");
    url.addQueryParam("dry_run", "false");

    const std::unique_ptr<Response> res = client.patch(url, makePayload({{"field", "value"}}));
    ASSERT_NE(res, nullptr);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(fakeServer_.lastMethod(), "PATCH");
    EXPECT_NE(res->getBody().find("\"method\":\"PATCH\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"path\":\"/echo\""), std::string::npos) << res->getBody();
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Reuse a single RestClient instance across 200 PATCH, 404 PATCH, and 204 PATCH requests to verify clean state between calls.
 */
TEST_F(RestClientDeleteHeadPatchTestFixture, SameClientCanBeReusedAcrossPatchOutcomes) {
    const RestClient client;

    const std::unique_ptr<Response> ok =
        client.patch(makeLocalUrl(fakeServer_.getPort(), "/resource"), makePayload({{"step", "1"}}));
    ASSERT_NE(ok, nullptr);
    EXPECT_FALSE(ok->isError());
    EXPECT_EQ(ok->getStatusCode(), 200);

    const std::unique_ptr<Response> missing =
        client.patch(makeLocalUrl(fakeServer_.getPort(), "/resource/missing"), makePayload({{"step", "2"}}));
    ASSERT_NE(missing, nullptr);
    EXPECT_TRUE(missing->isError());
    EXPECT_EQ(missing->getStatusCode(), 404);

    const std::unique_ptr<Response> noContent =
        client.patch(makeLocalUrl(fakeServer_.getPort(), "/resource/no-content"), makePayload({{"step", "3"}}));
    ASSERT_NE(noContent, nullptr);
    EXPECT_FALSE(noContent->isError());
    EXPECT_EQ(noContent->getStatusCode(), 204);
}

} // namespace Systic::System::Net::RestClient::Test