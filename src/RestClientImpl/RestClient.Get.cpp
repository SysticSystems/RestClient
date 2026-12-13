module;

#include <cstdint>
#include <memory>
#include <httplib.h>

module Systic.System.Net.RestClient;

import :Transport;

namespace Systic::System::Net::RestClient {
    std::unique_ptr<Response::Response> RestClient::get(
        const Request::Url& url,
        const Common::HeadersBag& headers
    ) const {
        httplib::Client cli = Transport::makeClient(url);

        auto httplibHeaders = Transport::convertHeaders(headers);

        auto res = cli.Get(url.getPath(), httplibHeaders);

        if (!res) [[unlikely]] {
            return Transport::makeErrorResponse(
                Response::ResponseBodyStatus::UnreachableHost,
                "HTTP GET request failed: connection error or timeout."
            );
        }

        return Transport::buildHttpResponse(
            res->status,
            res->body,
            Transport::extractResponseHeaders(res->headers)
        );
    }
}