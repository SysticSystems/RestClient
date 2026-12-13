module;

#include <string>
#include <utility>

export module Systic.System.Net.RestClient:ResponseBody;

export import :ResponseBodyStatus;

/**
 * @Goal Holds the payload body and transfer status of an HTTP response.
 * @RecommendedUsage Store inside a Response object to represent the received body and status.
 * @UnrecommendedUsage Do not use standalone for HTTP header inspection; use Response instead.
 */
export namespace Systic::System::Net::RestClient::Response {
    class ResponseBody {
    private:
        std::string body;
        ResponseBodyStatus status = ResponseBodyStatus::UnknownError;
        int statusCode = 0;

    public:
        ResponseBody() = default;
        ~ResponseBody() = default;

        ResponseBody(std::string body, ResponseBodyStatus status, int statusCode) noexcept
            : body(std::move(body)),
              status(status),
              statusCode(statusCode) {}

        /**
         * @Goal Retrieves the raw response body string.
         * @Kind Getter
         * @Complexity O(1)
         */
        [[nodiscard]] const std::string& getBody() const noexcept {
            return this->body;
        }

        /**
         * @Goal Retrieves the mapped response body status.
         * @Kind Getter
         * @Complexity O(1)
         */
        [[nodiscard]] ResponseBodyStatus getStatus() const noexcept {
            return this->status;
        }

        /**
         * @Goal Retrieves the raw HTTP status code (0 if no transport response was received).
         * @Kind Getter
         * @Complexity O(1)
         */
        [[nodiscard]] int getStatusCode() const noexcept {
            return this->statusCode;
        }

        /**
         * @Goal Indicates whether this response represents a non-OK or failed state.
         * @Kind Query
         * @Complexity O(1)
         */
        [[nodiscard]] virtual bool isError() const noexcept {
            return this->status != ResponseBodyStatus::Ok;
        }
    };
}