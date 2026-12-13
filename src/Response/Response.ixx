module;

#include <memory>
#include <string>
#include <utility>

export module Systic.System.Net.RestClient:Response;

export import :Headers;
export import :ResponseBody;
export import :ResponseBodyStatus;

/**
 * @Goal Aggregates HTTP response headers and response body/status into a single return type.
 * @RecommendedUsage Return from RestClient operations and subclass for ErrorResponse.
 * @UnrecommendedUsage Do not instantiate directly for uninitialized responses; prefer factory/client return values.
 */
export namespace Systic::System::Net::RestClient::Response {
    using ResponseHeadersBag = Systic::System::Net::RestClient::Common::HeadersBag;

    class Response {
    private:
        ResponseHeadersBag headers;
        ResponseBody body;

    public:
        Response() = default;
        virtual ~Response() = default;

        Response(
            ResponseHeadersBag headers,
            std::string bodyText,
            ResponseBodyStatus status,
            int statusCode
        )
            : headers(std::move(headers)),
              body(std::move(bodyText), status, statusCode) {}

        Response(ResponseHeadersBag headers, ResponseBody body)
            : headers(std::move(headers)),
              body(std::move(body)) {}

        /**
         * @Goal Accesses the collection of HTTP response headers.
         * @Kind Getter
         * @Complexity O(1)
         */
        [[nodiscard]] const ResponseHeadersBag& getHeaders() const noexcept {
            return this->headers;
        }

        /**
         * @Goal Retrieves a single response header value by name (empty string if absent).
         * @Kind Getter
         * @Complexity O(log H) where H is the number of headers
         */
        [[nodiscard]] std::string getHeader(const std::string& name) const {
            return this->headers.getHeader(name);
        }

        /**
         * @Goal Checks whether a response header with the given name exists.
         * @Kind Query
         * @Complexity O(log H) where H is the number of headers
         */
        [[nodiscard]] bool hasHeader(const std::string& name) const {
            return this->headers.hasHeader(name);
        }

        /**
         * @Goal Accesses the underlying ResponseBody object.
         * @Kind Getter
         * @Complexity O(1)
         */
        [[nodiscard]] const ResponseBody& getResponseBody() const noexcept {
            return this->body;
        }

        /**
         * @Goal Retrieves the response body string.
         * @Kind Getter
         * @Complexity O(1)
         */
        [[nodiscard]] const std::string& getBody() const noexcept {
            return this->body.getBody();
        }

        /**
         * @Goal Retrieves the mapped ResponseBodyStatus.
         * @Kind Getter
         * @Complexity O(1)
         */
        [[nodiscard]] ResponseBodyStatus getStatus() const noexcept {
            return this->body.getStatus();
        }

        /**
         * @Goal Retrieves the raw HTTP status code.
         * @Kind Getter
         * @Complexity O(1)
         */
        [[nodiscard]] int getStatusCode() const noexcept {
            return this->body.getStatusCode();
        }

        /**
         * @Goal Indicates whether this response represents an error condition.
         * @Kind Query
         * @Complexity O(1)
         */
        [[nodiscard]] virtual bool isError() const noexcept {
            return this->body.isError();
        }
    };
}