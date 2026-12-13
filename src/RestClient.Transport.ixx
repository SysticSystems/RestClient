module;

#include <cstdint>
#include <memory>
#include <string>
#include <httplib.h>

module Systic.System.Net.RestClient:Transport;

import Systic.System.Net.RestClient;


/**
 * @Goal Internal transport helpers shared across RestClient method implementation units.
 * @RecommendedUsage Import via `import :Transport;` inside RestClient implementation files only.
 * @UnrecommendedUsage Do not export or call from external consumers outside Systic.System.Net.RestClient.
 */
namespace Systic::System::Net::RestClient::Transport {
    /**
     * @Goal Configures TCP socket options (such as BBR congestion control) for outbound connections.
     * @Kind Helper
     * @Complexity O(1)
     */
    void configureSocket(socket_t sock);

    /**
     * @Goal Converts a Common::HeadersBag into cpp-httplib request headers.
     * @Kind Helper
     * @Complexity O(H) where H is the number of headers
     */
    [[nodiscard]] httplib::Headers convertHeaders(const Common::HeadersBag& headersBag);

    /**
     * @Goal Extracts raw cpp-httplib response headers into a Common::HeadersBag.
     * @Kind Helper
     * @Complexity O(H) where H is the number of response headers
     */
    [[nodiscard]] Common::HeadersBag extractResponseHeaders(const httplib::Headers& rawHeaders);

    /**
     * @Goal Constructs a configured cpp-httplib Client for the target Url.
     * @Kind Helper
     * @Complexity O(1)
     */
    [[nodiscard]] httplib::Client makeClient(const Request::Url& url);

    /**
     * @Goal Maps an HTTP status code to ResponseBodyStatus.
     * @Kind Helper
     * @Complexity O(1)
     */
    [[nodiscard]] Response::ResponseBodyStatus mapHttpStatus(int httpStatus) noexcept;

    /**
     * @Goal Builds a heap-allocated ErrorResponse wrapped in std::unique_ptr<Response>.
     * @Kind Helper
     * @Complexity O(1)
     */
    [[nodiscard]] std::unique_ptr<Response::Response> makeErrorResponse(
        Response::ResponseBodyStatus status,
        const std::string& message,
        int httpStatusCode = 0,
        Common::HeadersBag headers = {}
    );

    /**
     * @Goal Builds a Response or ErrorResponse depending on the mapped HTTP status.
     * @Kind Helper
     * @Complexity O(1)
     */
    [[nodiscard]] std::unique_ptr<Response::Response> buildHttpResponse(
        int httpStatus,
        std::string body,
        Common::HeadersBag headers = {}
    );

    /**
    - @Goal Adapts a structured ProgressCallback into a (current, total) transport callback compatible with httplib.
    - @Kind FactoryMethod
    - @Complexity O(1) per adaptation; O(1) per invocation
     */
    std::function<void(std::size_t, std::size_t, std::int64_t, std::uint64_t)> makeTransportProgressCallback(
        const ProgressCallback& onProgress
    );
}