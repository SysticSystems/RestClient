module;

#include <string>
#include <utility>

export module Systic.System.Net.RestClient:ErrorResponse;

export import :Response;

/**
 * @Goal Represents a failed or non-OK HTTP/transport response with diagnostic details and headers.
 * @RecommendedUsage Return when a request encounters transport errors, aborts, or error HTTP status codes.
 * @UnrecommendedUsage Do not use for normal 2xx responses.
 */
export namespace Systic::System::Net::RestClient::Response {
    class ErrorResponse : public Response {
    private:
        std::string errorMessage;

    public:
        ErrorResponse() = default;
        ~ErrorResponse() override = default;

        ErrorResponse(
            ResponseHeadersBag headers,
            std::string message,
            ResponseBodyStatus status,
            int statusCode = 0
        )
            : Response(std::move(headers), message, status, statusCode),
              errorMessage(std::move(message)) {}

        /**
         * @Goal Retrieves the error message describing the failure.
         * @Kind Getter
         * @Complexity O(1)
         */
        [[nodiscard]] const std::string& getErrorMessage() const noexcept {
            return this->errorMessage;
        }

        /**
         * @Goal Always reports true for an ErrorResponse.
         * @Kind Query
         * @Complexity O(1)
         */
        [[nodiscard]] bool isError() const noexcept override {
            return true;
        }
    };
}