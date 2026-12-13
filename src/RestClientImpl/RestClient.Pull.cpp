module;

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <httplib.h>

module Systic.System.Net.RestClient;

import Systic.System.Concurrency.Asynchronous.Queue.DrainingQueueProcessor;
import :Transport;
import :Chunk;

namespace Systic::System::Net::RestClient {

    using DrainingQueueProcessorType =
        Systic::System::Concurrency::Asynchronous::Queue::DrainingQueueProcessor<Chunk, 4>;

    std::unique_ptr<Response::Response> RestClient::pull(
        const Request::Url& url,
        PullChunkCallback onChunk,
        const Common::HeadersBag& headers,
        ProgressCallback onProgress
    ) const {
        if (!onChunk) [[unlikely]] {
            return Transport::makeErrorResponse(
                Response::ResponseBodyStatus::BadRequest,
                "HTTP pull requires a valid chunk callback."
            );
        }

        httplib::Client cli = Transport::makeClient(url);
        cli.set_follow_location(true);

        auto httplibHeaders = Transport::convertHeaders(headers);
        Common::HeadersBag respHeaders;
        auto progressCb = Transport::makeTransportProgressCallback(onProgress);

        DrainingQueueProcessorType drainingQueue(4096, std::move(onChunk));

        auto onDataReceived = [&drainingQueue](
            const char* data,
            std::size_t len
        ) -> bool {
            if (data == nullptr || len == 0) {
                return true;
            }

            auto buffer = std::make_unique<std::byte[]>(len);
            std::copy_n(
                reinterpret_cast<const std::byte*>(data),
                len,
                buffer.get()
            );

            std::unique_ptr<Chunk> chunk = std::make_unique<Chunk>(
                ChunkType::Data,
                std::move(buffer),
                len,
                -1
            );
            return drainingQueue.enqueue(std::move(chunk)).isOk();
        };

        auto res = cli.Get(
            url.getPath(),
            httplibHeaders,
            onDataReceived
        );

        drainingQueue.drainAndJoin();

        if (!res) [[unlikely]] {
            return Transport::makeErrorResponse(
                Response::ResponseBodyStatus::UnreachableHost,
                "HTTP pull request failed: connection error or timeout."
            );
        }

        const int finalStatus = res->status;
        auto finalHeaders = Transport::extractResponseHeaders(res->headers);
        return Transport::buildHttpResponse(
            finalStatus,
            "",
            respHeaders.getRaw().empty() ? finalHeaders : respHeaders
        );
    }

} // namespace Systic::System::Net::RestClient