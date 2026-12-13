module;

#include <cstdint>
#include <cstring>
#include <memory>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <string>
#include <sys/socket.h>
#include <utility>
#include <httplib.h>

module Systic.System.Net.RestClient;

import :Transport;

namespace Systic::System::Net::RestClient::Transport {
    void configureSocket(socket_t sock) {
        if (sock != INVALID_SOCKET) {
            const char* cc = "bbr";
            setsockopt(sock, IPPROTO_TCP, TCP_CONGESTION, cc, static_cast<socklen_t>(std::strlen(cc)));
        }
    }

    httplib::Headers convertHeaders(const Common::HeadersBag& headersBag) {
        httplib::Headers result;
        for (const auto& [key, value] : headersBag.getRaw()) {
            result.emplace(key, value);
        }
        return result;
    }

    Common::HeadersBag extractResponseHeaders(const httplib::Headers& rawHeaders) {
        Common::HeadersBag bag;
        for (const auto& [key, value] : rawHeaders) {
            bag.addHeader(key, value);
        }
        return bag;
    }

    httplib::Client makeClient(const Request::Url& url) {
        httplib::Client cli(url.getHost(), static_cast<int>(url.getPort()));
        cli.set_socket_options(configureSocket);
        return cli;
    }

    Response::ResponseBodyStatus mapHttpStatus(int httpStatus) noexcept {
        if (httpStatus >= 200 && httpStatus < 300) {
            return Response::ResponseBodyStatus::Ok;
        }
        if (httpStatus >= 300 && httpStatus < 400) {
            return Response::ResponseBodyStatus::Redirect;
        }
        if (httpStatus == 400) {
            return Response::ResponseBodyStatus::BadRequest;
        }
        if (httpStatus == 401 || httpStatus == 403) {
            return Response::ResponseBodyStatus::AccessDenied;
        }
        if (httpStatus == 404) {
            return Response::ResponseBodyStatus::NotFound;
        }
        if (httpStatus >= 500) {
            return Response::ResponseBodyStatus::ServerError;
        }
        return Response::ResponseBodyStatus::UnknownError;
    }

    std::unique_ptr<Response::Response> makeErrorResponse(
        Response::ResponseBodyStatus status,
        const std::string& message,
        int httpStatusCode,
        Common::HeadersBag headers
    ) {
        return std::make_unique<Response::ErrorResponse>(
            std::move(headers),
            message,
            status,
            httpStatusCode
        );
    }

    std::unique_ptr<Response::Response> buildHttpResponse(
        int httpStatus,
        std::string body,
        Common::HeadersBag headers
    ) {
        const Response::ResponseBodyStatus mapped = mapHttpStatus(httpStatus);
        if (mapped == Response::ResponseBodyStatus::Ok) {
            return std::make_unique<Response::Response>(
                std::move(headers),
                std::move(body),
                mapped,
                httpStatus
            );
        }
        return std::make_unique<Response::ErrorResponse>(
            std::move(headers),
            std::move(body),
            mapped,
            httpStatus
        );
    }

    /**
    - @Goal Adapts a ProgressCallback into a transport callback matching httplib's invocation signature.
    - @Kind FactoryMethod
    - @Complexity O(1)
    */
    std::function<void(std::size_t, std::size_t, std::int64_t, std::uint64_t)> makeTransportProgressCallback(
        const ProgressCallback& onProgress
    ) {
        return [&onProgress](
            std::size_t offset,
            std::size_t length,
            std::int64_t totalBytes,
            std::uint64_t chunkIndex
        ) -> void {
            if (!onProgress) {
                return;
            }

            const TransferProgress progress{
                .processedBytes = static_cast<std::int64_t>(offset + length),
                .totalBytes = totalBytes,
                .offset = static_cast<std::uint64_t>(offset),
                .chunkIndex = chunkIndex
            };

            onProgress(progress);
        };
    }
}