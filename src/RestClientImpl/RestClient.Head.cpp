module;

#include <memory>
#include <httplib.h>

module Systic.System.Net.RestClient;

import :Transport;
import :Chunk;

namespace Systic::System::Net::RestClient {
    std::unique_ptr<Response::Response> RestClient::head(
        const Request::Url& url,
        const Common::HeadersBag& headers
    ) const {

        httplib::Client cli = Transport::makeClient(url);
        auto res = cli.Head(url.getPath(), Transport::convertHeaders(headers));

        if (!res) [[unlikely]] {
            return Transport::makeErrorResponse(
                Response::ResponseBodyStatus::UnreachableHost,
                "HTTP HEAD request failed: connection error or timeout."
            );
        }

        return Transport::buildHttpResponse(
            res->status,
            "",
            Transport::extractResponseHeaders(res->headers)
        );
    }
}