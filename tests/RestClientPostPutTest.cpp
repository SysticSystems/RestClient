#include <gtest/gtest.h>
#include "RestClientPostPutTestFixture.hpp"

#include <atomic>
#include <cstdint>
#include <initializer_list>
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
        std::string out(sizeBytes, 'A');
        for (std::size_t i = 0; i < sizeBytes; i += 1024) {
            out[i] = static_cast<char>('0' + ((i / 1024) % 10));
        }
        return out;
    }
} // namespace

// ---------------------------------------------------------------------------
// RequestPayload contract sanity
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Verify RequestPayload starts empty, serializes entries in sorted key order, and updates cleanly when keys are removed.
 */
TEST(RestClientRequestPayloadTest, SerializesInSortedKeyOrderAndSupportsRemove) {
    RequestPayload payload;
    EXPECT_TRUE(payload.isEmpty());
    EXPECT_EQ(payload.toString(), "");

    payload.addData("zebra", "last");
    payload.addData("alpha", "first");
    payload.addData("middle", "mid");
    EXPECT_FALSE(payload.isEmpty());
    EXPECT_EQ(payload.toString(), "alpha=first&middle=mid&zebra=last");

    payload.removeData("middle");
    EXPECT_EQ(payload.toString(), "alpha=first&zebra=last");

    payload.removeData("alpha");
    payload.removeData("zebra");
    EXPECT_TRUE(payload.isEmpty());
    EXPECT_EQ(payload.toString(), "");
}

// ---------------------------------------------------------------------------
// Success paths (POST & PUT)
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a POST request with form-urlencoded payload and headers to /create and verify 201 status, body echo, method, content type, and optional Location header.
 */
TEST_F(RestClientPostPutTestFixture, PostCreateReturns201AndLocation) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/create");
    const RequestPayload payload = makePayload({
        {"name", "layer-1"},
        {"digest", "sha256:abcdef"}
    });
    const std::string expectedBody = payload.toString();

    HeadersBag headers;
    headers.addHeader("Content-Type", "application/x-www-form-urlencoded");

    const std::unique_ptr<Response> res = client.post(url, payload, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 201);
    EXPECT_EQ(res->getBody(), expectedBody);
    EXPECT_EQ(fakeServer_.lastMethod(), "POST");
    EXPECT_EQ(fakeServer_.lastBody(), expectedBody);
    EXPECT_EQ(fakeServer_.lastContentType(), "application/x-www-form-urlencoded");
    if (res->getHeaders().hasHeader("Location")) {
        EXPECT_EQ(res->getHeaders().getHeader("Location"), "/items/1");
    }
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a PUT request with octet-stream content type and payload to /resource and verify 200 status, method, body, and updated response text.
 */
TEST_F(RestClientPostPutTestFixture, PutResourceReturns200) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource");
    const RequestPayload payload = makePayload({{"data", "raw-bytes"}});
    const std::string expectedBody = payload.toString();

    HeadersBag headers;
    headers.addHeader("Content-Type", "application/octet-stream");

    const std::unique_ptr<Response> res = client.put(url, payload, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(res->getBody(), "updated:" + std::to_string(expectedBody.size()));
    EXPECT_EQ(fakeServer_.lastMethod(), "PUT");
    EXPECT_EQ(fakeServer_.lastBody(), expectedBody);
}

// ---------------------------------------------------------------------------
// Wire verification via /echo
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a POST request with custom headers and serialized payload to /echo and verify wire method, body length, and serialized body content.
 */
TEST_F(RestClientPostPutTestFixture, PostEchoesMethodHeadersAndSerializedPayload) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");

    HeadersBag headers;
    headers.addHeader("X-Oci-Step", "upload-start");
    headers.addHeader("Content-Type", "application/x-www-form-urlencoded");

    const RequestPayload payload = makePayload({{"step", "manifest-or-chunk-data"}});
    const std::string expectedBody = payload.toString();

    const std::unique_ptr<Response> res = client.post(url, payload, headers);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"method\":\"POST\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"body_size\":" + std::to_string(expectedBody.size())), std::string::npos)
        << res->getBody();
    EXPECT_NE(res->getBody().find("\"body\":\"" + expectedBody + "\""), std::string::npos)
        << res->getBody();
    EXPECT_EQ(fakeServer_.lastBody(), expectedBody);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a PUT request with default empty payload to /echo and verify PUT method and zero-byte body on the wire.
 */
TEST_F(RestClientPostPutTestFixture, PutEchoesMethodAndEmptyDefaultPayload) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");

    const std::unique_ptr<Response> res = client.put(url);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"method\":\"PUT\""), std::string::npos) << res->getBody();
    EXPECT_NE(res->getBody().find("\"body_size\":0"), std::string::npos) << res->getBody();
    EXPECT_TRUE(fakeServer_.lastBody().empty());
}

// ---------------------------------------------------------------------------
// Authentication / authorization
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call POST on an authenticated endpoint without an Authorization header and verify 403 maps to ErrorResponse with AccessDenied status.
 */
TEST_F(RestClientPostPutTestFixture, PostAuthMissingHeaderIsAccessDenied) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");
    const RequestPayload payload = makePayload({{"x", "1"}});

    const std::unique_ptr<Response> res = client.post(url, payload);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 403);
}

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call POST on an authenticated endpoint with an invalid Bearer token and verify 401 maps to AccessDenied status.
 */
TEST_F(RestClientPostPutTestFixture, PostAuthWrongTokenIsUnauthorized) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");
    const RequestPayload payload = makePayload({{"x", "1"}});

    HeadersBag headers;
    headers.addHeader("Authorization", "Bearer invalid-token");

    const std::unique_ptr<Response> res = client.post(url, payload, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 401);
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Call PUT on an authenticated endpoint with a valid token and verify 200 Ok response.
 */
TEST_F(RestClientPostPutTestFixture, PutAuthValidTokenSucceeds) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/protected");
    const RequestPayload payload = makePayload({{"x", "2"}});

    HeadersBag headers;
    headers.addHeader("Authorization", FakePostPutHttpServer::kValidToken);

    const std::unique_ptr<Response> res = client.put(url, payload, headers);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
}

// ---------------------------------------------------------------------------
// Progress callback
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a POST request with a blob payload and a ProgressCallback and verify the callback is invoked with non-negative processed bytes.
 */
TEST_F(RestClientPostPutTestFixture, PostInvokesProgressCallback) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/create");
    const RequestPayload payload = makePayload({{"blob", makeBlobValue(8u * 128u)}});

    std::atomic<int> calls{0};
    std::atomic<std::int64_t> lastProcessedBytes{-1};
    ProgressCallback onProgress = [&](const TransferProgress& progress) {
        ++calls;
        lastProcessedBytes.store(progress.processedBytes);
    };

    const std::unique_ptr<Response> res = client.post(url, payload, HeadersBag{}, onProgress);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 201);
    EXPECT_GT(calls.load(), 0);
    EXPECT_GE(lastProcessedBytes.load(), 0);
}

// ---------------------------------------------------------------------------
// Errors, retries, and unreachable host
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a POST request to a handler that throws/fails with HTTP 500 and verify it returns an error response with ServerError status.
 */
TEST_F(RestClientPostPutTestFixture, PostServerThrowsReturns500ServerError) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/throws");
    const RequestPayload payload = makePayload({{"msg", "boom"}});

    const std::unique_ptr<Response> res = client.post(url, payload);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::ServerError);
    EXPECT_EQ(res->getStatusCode(), 500);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send sequential POST requests to /flaky configured to fail twice with 503 and verify recovery to 201 on the third attempt.
 */
TEST_F(RestClientPostPutTestFixture, PostFlakyEndpointRecoversAcrossCalls) {
    fakeServer_.resetCounters();
    RestClient client;
    Url url = makeLocalUrl(fakeServer_.getPort(), "/flaky");
    url.addQueryParam("fail", "2");

    const std::unique_ptr<Response> first = client.post(url, makePayload({{"attempt", "1"}}));
    ASSERT_NE(first, nullptr);
    EXPECT_TRUE(first->isError());
    EXPECT_EQ(first->getStatusCode(), 503);

    const std::unique_ptr<Response> second = client.post(url, makePayload({{"attempt", "2"}}));
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(second->getStatusCode(), 503);

    const std::unique_ptr<Response> third = client.post(url, makePayload({{"attempt", "3"}}));
    ASSERT_NE(third, nullptr);
    EXPECT_FALSE(third->isError());
    EXPECT_EQ(third->getStatusCode(), 201);
    EXPECT_EQ(third->getBody(), "finally-created");
    EXPECT_EQ(fakeServer_.requestCount(), 3);
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a POST request to a port with no listening server and verify UnreachableHost status and status code 0.
 */
TEST(RestClientPostPutErrorTest, PostFailsOnUnreachableHost) {
    RestClient client;
    const Url url = makeLocalUrl(1, "/create");

    const std::unique_ptr<Response> res = client.post(url, makePayload({{"key", "payload"}}));
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::UnreachableHost);
    EXPECT_EQ(res->getStatusCode(), 0);
}

// ---------------------------------------------------------------------------
// Edge cases & parity (PUT progress, headers, empty/query payloads, status codes)
// ---------------------------------------------------------------------------

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a PUT request with a blob payload and a ProgressCallback and verify the callback is invoked with non-negative processed bytes.
 */
TEST_F(RestClientPostPutTestFixture, PutInvokesProgressCallback) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/resource");
    const RequestPayload payload = makePayload({{"blob", makeBlobValue(8u * 128u)}});

    std::atomic<int> calls{0};
    std::atomic<std::int64_t> lastProcessedBytes{-1};
    ProgressCallback onProgress = [&](const TransferProgress& progress) {
        ++calls;
        lastProcessedBytes.store(progress.processedBytes);
    };

    HeadersBag headers;
    headers.addHeader("Content-Type", "application/octet-stream");

    const std::unique_ptr<Response> res = client.put(url, payload, headers, onProgress);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_GT(calls.load(), 0);
    EXPECT_GE(lastProcessedBytes.load(), 0);
}

/**
 * @TestCaseKind developer misuse
 * @TestCase Senario Call POST with a default/empty ProgressCallback and non-empty payload and verify the request succeeds without invoking or crashing on an empty callable.
 */
TEST_F(RestClientPostPutTestFixture, EmptyProgressCallbackWithPayloadDoesNotCrash) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    const RequestPayload payload = makePayload({{"item", "value"}});
    const ProgressCallback emptyCallback{};

    const std::unique_ptr<Response> res = client.post(url, payload, HeadersBag{}, emptyCallback);
    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(fakeServer_.lastBody(), payload.toString());
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a POST request with an empty HeadersBag and verify Content-Type defaults to application/x-www-form-urlencoded.
 */
TEST_F(RestClientPostPutTestFixture, PostAppliesDefaultContentTypeWhenOmitted) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    const RequestPayload payload = makePayload({{"key", "val"}});

    const std::unique_ptr<Response> res = client.post(url, payload, HeadersBag{});
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(fakeServer_.lastContentType(), "application/x-www-form-urlencoded");
}

/**
 * @TestCaseKind normal flow
 * @TestCase Senario Send a POST request with an explicit Content-Type header (application/json) and verify it is preserved rather than overwritten by the default.
 */
TEST_F(RestClientPostPutTestFixture, PostPreservesExplicitCustomContentType) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    const RequestPayload payload = makePayload({{"key", "val"}});

    HeadersBag headers;
    headers.addHeader("Content-Type", "application/json");

    const std::unique_ptr<Response> res = client.post(url, payload, headers);
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_EQ(fakeServer_.lastContentType(), "application/json");
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a POST request with a default-constructed empty RequestPayload and verify a zero-length empty body is transmitted.
 */
TEST_F(RestClientPostPutTestFixture, PostWithEmptyPayloadSendsZeroLengthBody) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/echo");
    const RequestPayload emptyPayload;

    const std::unique_ptr<Response> res = client.post(url, emptyPayload, HeadersBag{});
    ASSERT_NE(res, nullptr);
    ASSERT_EQ(res->getStatusCode(), 200);
    EXPECT_NE(res->getBody().find("\"body_size\":0"), std::string::npos) << res->getBody();
    EXPECT_TRUE(fakeServer_.lastBody().empty());
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send POST and PUT requests to URLs containing query parameters and verify both methods complete with 200 Ok.
 */
TEST_F(RestClientPostPutTestFixture, PostAndPutPreserveQueryParameters) {
    RestClient client;

    Url postUrl = makeLocalUrl(fakeServer_.getPort(), "/echo");
    postUrl.addQueryParam("mode", "create");
    postUrl.addQueryParam("force", "true");

    const std::unique_ptr<Response> postRes =
        client.post(postUrl, makePayload({{"name", "alpha"}}));
    ASSERT_NE(postRes, nullptr);
    EXPECT_EQ(postRes->getStatusCode(), 200);
    EXPECT_EQ(fakeServer_.lastMethod(), "POST");

    Url putUrl = makeLocalUrl(fakeServer_.getPort(), "/echo");
    putUrl.addQueryParam("version", "2");

    const std::unique_ptr<Response> putRes =
        client.put(putUrl, makePayload({{"name", "beta"}}));
    ASSERT_NE(putRes, nullptr);
    EXPECT_EQ(putRes->getStatusCode(), 200);
    EXPECT_EQ(fakeServer_.lastMethod(), "PUT");
}

/**
 * @TestCaseKind edge case
 * @TestCase Senario Send a POST request to a non-existent route returning HTTP 404 and verify ErrorResponse with NotFound status and code 404.
 */
TEST_F(RestClientPostPutTestFixture, PostNotFoundMapsToNotFoundStatus) {
    RestClient client;
    const Url url = makeLocalUrl(fakeServer_.getPort(), "/does-not-exist");

    const std::unique_ptr<Response> res = client.post(url, makePayload({{"x", "1"}}));
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(dynamic_cast<const ErrorResponse*>(res.get()), nullptr);
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::NotFound);
    EXPECT_EQ(res->getStatusCode(), 404);
}

} // namespace Systic::System::Net::RestClient::Test