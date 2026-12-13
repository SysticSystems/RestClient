module;

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <httplib.h>

module Systic.System.Net.RestClient;

import :Transport;

namespace Systic::System::Net::RestClient {
    std::unique_ptr<Response::Response> RestClient::post(
        const Request::Url& url,
        const Request::RequestPayload& payload,
        const Common::HeadersBag& headers,
        ProgressCallback onProgress
    ) const {
        const std::string body = payload.toString();

        Common::HeadersBag requestHeaders = headers;
        if (!requestHeaders.hasHeader("Content-Type")) {
            requestHeaders.addHeader("Content-Type", "application/x-www-form-urlencoded");
        }

        httplib::Client client = Transport::makeClient(url);

        httplib::Request request;
        request.method = "POST";
        request.path = url.getPath();
        request.headers = Transport::convertHeaders(requestHeaders);
        request.body = body;

        if (onProgress) {
            request.progress = [onProgress](std::size_t current, std::size_t total) -> bool {
                const TransferProgress progress{
                    .processedBytes = static_cast<std::int64_t>(current),
                    .totalBytes = static_cast<std::int64_t>(total)
                };
                onProgress(progress);
                return true;
            };
        }

        auto res = client.send(request);
        if (!res) [[unlikely]] {
            return Transport::makeErrorResponse(
                Response::ResponseBodyStatus::UnreachableHost,
                "HTTP POST request failed: connection error or timeout."
            );
        }

        return Transport::buildHttpResponse(
            res->status,
            res->body,
            Transport::extractResponseHeaders(res->headers)
        );
    }
}