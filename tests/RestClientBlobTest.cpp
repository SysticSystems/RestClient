#include <gtest/gtest.h>
#include "RestClientBlobTestFixture.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

import Systic.System.Net.RestClient;

namespace Systic::System::Net::RestClient::Test {

using Systic::System::Net::RestClient::ProgressCallback;
using Systic::System::Net::RestClient::PullChunkCallback;
using Systic::System::Net::RestClient::PushChunkCallback;
using Systic::System::Net::RestClient::RestClient;
using Systic::System::Net::RestClient::Common::HeadersBag;
using Systic::System::Net::RestClient::Request::Url;
using Systic::System::Net::RestClient::Response::Response;
using Systic::System::Net::RestClient::Response::ResponseBodyStatus;

namespace {
    Url makeLocalUrl(int port, const std::string& path = "", bool secure = false) {
        return Url("127.0.0.1", static_cast<std::uint16_t>(port), path, secure);
    }

    // Pulls a stream while verifying every chunk's deterministic byte pattern.
    // Returns false if any chunk fails pattern verification.
    PullChunkCallback makeVerifyingPullCallback(std::atomic<std::uint64_t>& totalPulledBytes,
                                              std::atomic<bool>& patternValid,
                                              std::atomic<int>& chunkCount) {
        return [&](const char* data, std::size_t len) -> bool {
            if (data == nullptr || len == 0) {
                return true;
            }
            const std::uint64_t offset = totalPulledBytes.fetch_add(static_cast<std::uint64_t>(len));
            if (!FakeBlobHttpServer::verifyPattern(data, len, offset)) {
                patternValid.store(false);
                return false;
            }
            ++chunkCount;
            return true;
        };
    }

    // Produces a deterministic blob of `totalSize` bytes in chunks up to `maxLen`.
    PushChunkCallback makePatternPushCallback(std::uint64_t totalSize,
                                            std::atomic<std::uint64_t>& totalPushedBytes,
                                            std::atomic<int>& chunkCount) {
        return [totalSize, &totalPushedBytes, &chunkCount](char* data, std::size_t maxLen) -> std::int64_t {
            const std::uint64_t currentOffset = totalPushedBytes.load();
            if (currentOffset >= totalSize) {
                return 0; // clean EOF
            }
            if (data == nullptr || maxLen == 0) {
                return -1;
            }
            const std::uint64_t remaining = totalSize - currentOffset;
            const std::size_t toWrite = static_cast<std::size_t>(
                std::min<std::uint64_t>(remaining, static_cast<std::uint64_t>(maxLen))
            );
            FakeBlobHttpServer::fillPattern(data, toWrite, currentOffset);
            totalPushedBytes.fetch_add(static_cast<std::uint64_t>(toWrite));
            ++chunkCount;
            return static_cast<std::int64_t>(toWrite);
        };
    }
} // namespace

// ---------------------------------------------------------------------------
// PULL (streaming large / huge blobs)
// ---------------------------------------------------------------------------

TEST_F(RestClientBlobTestFixture, PullLargeBlobStreamsIntactWithVerifiedPattern) {
    constexpr std::uint64_t kBlobSize = 16ULL * 1024ULL * 1024ULL; // 16 MiB
    RestClient client;

    Url url = makeLocalUrl(fakeServer_.getPort(), "/blob/huge");
    url.addQueryParam("size", std::to_string(kBlobSize));

    std::atomic<std::uint64_t> pulledBytes{0};
    std::atomic<bool> patternValid{true};
    std::atomic<int> chunks{0};

    const std::unique_ptr<Response> res = client.pull(
        url,
        makeVerifyingPullCallback(pulledBytes, patternValid, chunks)
    );

    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_TRUE(patternValid.load());
    EXPECT_EQ(pulledBytes.load(), kBlobSize);
    EXPECT_GT(chunks.load(), 0);
}

TEST_F(RestClientBlobTestFixture, PullHugeOciBlobRouteStreamsWithoutCorruption) {
    constexpr std::uint64_t kHugeBlobSize = 64ULL * 1024ULL * 1024ULL; // 64 MiB
    RestClient client;

    const std::string digest = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    Url url = makeLocalUrl(fakeServer_.getPort(), "/v2/systic/oci-test/blobs/sha256:" + digest);
    url.addQueryParam("size", std::to_string(kHugeBlobSize));

    HeadersBag headers;
    headers.addHeader("Accept", "application/octet-stream");

    std::atomic<std::uint64_t> pulledBytes{0};
    std::atomic<bool> patternValid{true};
    std::atomic<int> chunks{0};
    std::atomic<int> progressCalls{0};

    ProgressCallback onProgress = [&](std::int64_t dlNow, std::int64_t, std::int64_t, std::int64_t) -> bool {
        ++progressCalls;
        EXPECT_GE(dlNow, 0);
        return true;
    };

    const std::unique_ptr<Response> res = client.pull(
        url,
        makeVerifyingPullCallback(pulledBytes, patternValid, chunks),
        headers,
        onProgress
    );

    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 200);
    EXPECT_TRUE(patternValid.load());
    EXPECT_EQ(pulledBytes.load(), kHugeBlobSize);
    EXPECT_GT(chunks.load(), 0);
    EXPECT_GT(progressCalls.load(), 0);
}

TEST_F(RestClientBlobTestFixture, PullAbortsWhenChunkCallbackReturnsFalse) {
    constexpr std::uint64_t kBlobSize = 32ULL * 1024ULL * 1024ULL; // 32 MiB
    RestClient client;

    Url url = makeLocalUrl(fakeServer_.getPort(), "/blob/huge");
    url.addQueryParam("size", std::to_string(kBlobSize));

    std::atomic<std::uint64_t> pulledBytes{0};
    PullChunkCallback abortAfterFirstChunk = [&](const char*, std::size_t len) -> bool {
        pulledBytes.fetch_add(static_cast<std::uint64_t>(len));
        return false;
    };

    const std::unique_ptr<Response> res = client.pull(url, abortAfterFirstChunk);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Aborted);
    EXPECT_LT(pulledBytes.load(), kBlobSize);
}

TEST_F(RestClientBlobTestFixture, PullAbortsWhenProgressCallbackReturnsFalse) {
    constexpr std::uint64_t kBlobSize = 16ULL * 1024ULL * 1024ULL;
    RestClient client;

    Url url = makeLocalUrl(fakeServer_.getPort(), "/blob/slow");
    url.addQueryParam("size", std::to_string(kBlobSize));
    url.addQueryParam("delay_ms", "5");

    std::atomic<std::uint64_t> pulledBytes{0};
    PullChunkCallback recordChunks = [&](const char*, std::size_t len) -> bool {
        pulledBytes.fetch_add(static_cast<std::uint64_t>(len));
        return true;
    };

    ProgressCallback abortImmediately = [](std::int64_t, std::int64_t, std::int64_t, std::int64_t) -> bool {
        return false;
    };

    const std::unique_ptr<Response> res = client.pull(url, recordChunks, HeadersBag{}, abortImmediately);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Aborted);
}

TEST_F(RestClientBlobTestFixture, PullTruncatedStreamIsReportedAsError) {
    constexpr std::uint64_t kDeclaredSize = 10ULL * 1024ULL * 1024ULL;
    RestClient client;

    Url url = makeLocalUrl(fakeServer_.getPort(), "/blob/truncated");
    url.addQueryParam("size", std::to_string(kDeclaredSize));

    std::atomic<std::uint64_t> pulledBytes{0};
    PullChunkCallback recordChunks = [&](const char*, std::size_t len) -> bool {
        pulledBytes.fetch_add(static_cast<std::uint64_t>(len));
        return true;
    };

    const std::unique_ptr<Response> res = client.pull(url, recordChunks);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_NE(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_LT(pulledBytes.load(), kDeclaredSize);
}

// ---------------------------------------------------------------------------
// PUSH (streaming large / huge blobs)
// ---------------------------------------------------------------------------

TEST_F(RestClientBlobTestFixture, PushLargeBlobStreamsAllBytesCleanly) {
    constexpr std::uint64_t kUploadSize = 16ULL * 1024ULL * 1024ULL; // 16 MiB
    fakeServer_.resetCounters();
    RestClient client;

    const Url url = makeLocalUrl(fakeServer_.getPort(), "/blob/upload");

    HeadersBag headers;
    headers.addHeader("Content-Type", "application/octet-stream");

    std::atomic<std::uint64_t> pushedBytes{0};
    std::atomic<int> chunks{0};
    std::atomic<int> progressCalls{0};

    ProgressCallback onProgress = [&](std::int64_t, std::int64_t, std::int64_t ulNow, std::int64_t) -> bool {
        ++progressCalls;
        EXPECT_GE(ulNow, 0);
        return true;
    };

    const std::unique_ptr<Response> res = client.push(
        url,
        kUploadSize,
        makePatternPushCallback(kUploadSize, pushedBytes, chunks),
        headers,
        onProgress
    );

    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Ok);
    EXPECT_EQ(res->getStatusCode(), 202);
    EXPECT_EQ(pushedBytes.load(), kUploadSize);
    EXPECT_GT(chunks.load(), 0);
    EXPECT_GT(progressCalls.load(), 0);
    EXPECT_EQ(fakeServer_.bytesReceived(), kUploadSize);
    if (res->getHeaders().hasHeader("Location")) {
        EXPECT_NE(res->getHeaders().getHeader("Location").find("/blobs/uploads/"), std::string::npos);
    }
}

TEST_F(RestClientBlobTestFixture, PushHugeOciBlobUploadSessionSucceeds) {
    constexpr std::uint64_t kHugeUploadSize = 64ULL * 1024ULL * 1024ULL; // 64 MiB
    fakeServer_.resetCounters();
    RestClient client;

    const Url url = makeLocalUrl(fakeServer_.getPort(), "/v2/systic/oci-test/blobs/uploads/");

    HeadersBag headers;
    headers.addHeader("Content-Type", "application/octet-stream");

    std::atomic<std::uint64_t> pushedBytes{0};
    std::atomic<int> chunks{0};

    const std::unique_ptr<Response> res = client.push(
        url,
        kHugeUploadSize,
        makePatternPushCallback(kHugeUploadSize, pushedBytes, chunks),
        headers
    );

    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 202);
    EXPECT_EQ(pushedBytes.load(), kHugeUploadSize);
    EXPECT_EQ(fakeServer_.bytesReceived(), kHugeUploadSize);
}

TEST_F(RestClientBlobTestFixture, PushAbortsWhenChunkCallbackReturnsNegative) {
    constexpr std::uint64_t kUploadSize = 16ULL * 1024ULL * 1024ULL;
    fakeServer_.resetCounters();
    RestClient client;

    const Url url = makeLocalUrl(fakeServer_.getPort(), "/blob/upload");

    std::atomic<std::uint64_t> pushedBytes{0};
    PushChunkCallback abortAfterFirstChunk = [&](char* data, std::size_t maxLen) -> std::int64_t {
        if (pushedBytes.load() > 0) {
            return -1; // signal abort mid-stream
        }
        const std::size_t n = static_cast<std::size_t>(
            std::min<std::uint64_t>(kUploadSize, static_cast<std::uint64_t>(maxLen))
        );
        FakeBlobHttpServer::fillPattern(data, n, 0);
        pushedBytes.fetch_add(static_cast<std::uint64_t>(n));
        return static_cast<std::int64_t>(n);
    };

    const std::unique_ptr<Response> res = client.push(url, kUploadSize, abortAfterFirstChunk);
    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::Aborted);
    EXPECT_LT(pushedBytes.load(), kUploadSize);
}

// ---------------------------------------------------------------------------
// Auth & retries on blob routes
// ---------------------------------------------------------------------------

TEST_F(RestClientBlobTestFixture, PushAuthMissingTokenIsAccessDenied) {
    constexpr std::uint64_t kUploadSize = 1024ULL * 1024ULL;
    RestClient client;

    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/blob/upload");

    std::atomic<std::uint64_t> pushedBytes{0};
    std::atomic<int> chunks{0};

    const std::unique_ptr<Response> res = client.push(
        url,
        kUploadSize,
        makePatternPushCallback(kUploadSize, pushedBytes, chunks)
    );

    ASSERT_NE(res, nullptr);
    EXPECT_TRUE(res->isError());
    EXPECT_EQ(res->getStatus(), ResponseBodyStatus::AccessDenied);
    EXPECT_EQ(res->getStatusCode(), 403);
}

TEST_F(RestClientBlobTestFixture, PushAuthValidTokenSucceeds) {
    constexpr std::uint64_t kUploadSize = 2ULL * 1024ULL * 1024ULL;
    RestClient client;

    const Url url = makeLocalUrl(fakeServer_.getPort(), "/auth/blob/upload");

    HeadersBag headers;
    headers.addHeader("Authorization", FakeBlobHttpServer::kValidToken);

    std::atomic<std::uint64_t> pushedBytes{0};
    std::atomic<int> chunks{0};

    const std::unique_ptr<Response> res = client.push(
        url,
        kUploadSize,
        makePatternPushCallback(kUploadSize, pushedBytes, chunks),
        headers
    );

    ASSERT_NE(res, nullptr);
    EXPECT_FALSE(res->isError()) << res->getBody();
    EXPECT_EQ(res->getStatusCode(), 202);
    EXPECT_EQ(pushedBytes.load(), kUploadSize);
}

TEST_F(RestClientBlobTestFixture, PushFlakyEndpointRecoversAcrossCalls) {
    constexpr std::uint64_t kUploadSize = 64ULL * 1024ULL;
    fakeServer_.resetCounters();
    RestClient client;

    Url url = makeLocalUrl(fakeServer_.getPort(), "/flaky/upload");
    url.addQueryParam("fail", "2");

    for (int attempt = 1; attempt <= 2; ++attempt) {
        std::atomic<std::uint64_t> pushedBytes{0};
        std::atomic<int> chunks{0};
        const std::unique_ptr<Response> res = client.push(
            url,
            kUploadSize,
            makePatternPushCallback(kUploadSize, pushedBytes, chunks)
        );
        ASSERT_NE(res, nullptr);
        EXPECT_TRUE(res->isError());
        EXPECT_EQ(res->getStatusCode(), 503);
    }

    std::atomic<std::uint64_t> finalPushed{0};
    std::atomic<int> finalChunks{0};
    const std::unique_ptr<Response> third = client.push(
        url,
        kUploadSize,
        makePatternPushCallback(kUploadSize, finalPushed, finalChunks)
    );
    ASSERT_NE(third, nullptr);
    EXPECT_FALSE(third->isError()) << third->getBody();
    EXPECT_EQ(third->getStatusCode(), 202);
    EXPECT_EQ(third->getBody(), "finally-accepted");
    EXPECT_EQ(finalPushed.load(), kUploadSize);
}

} // namespace Systic::System::Net::RestClient::Test