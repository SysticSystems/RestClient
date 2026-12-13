module;

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

export module Systic.System.Net.RestClient:Url;

/**
 * @Goal Represents a validated REST endpoint URL with host, port, path, scheme security, encoding, and query parameters.
 * @RecommendedUsage Construct explicitly or via Url::fromString() for cold initialization and OCI Location header resolution.
 * @UnrecommendedUsage Passing unvalidated strings or calling fromString() inside hot inner loops.
 * @Kind ModuleInterface
 * @Complexity O(1) for accessors; O(L) for parsing and formatting operations
 */
export namespace Systic::System::Net::RestClient::Request {

    enum class Encoding : std::uint8_t {
        Utf8,
        Ascii
    };

    class Url {
        private:
            std::string host;
            std::uint16_t port = 80;
            std::string path;
            bool isSecure = false;
            Encoding encoding = Encoding::Utf8;
            std::map<std::string, std::string> queryParams;

            [[nodiscard]] std::string normalizedPath() const;
            [[nodiscard]] static std::string encodeComponent(std::string_view value, Encoding enc);
            [[nodiscard]] static std::string decodeComponent(std::string_view encoded);
            void parseQueryString(std::string_view queryPart);

        public:
            Url() = delete;
            ~Url() = default;

            explicit Url(
                std::string host,
                std::uint16_t port = 80,
                std::string path = "",
                bool isSecure = false,
                Encoding encoding = Encoding::Utf8
            );

            /**
             * @Goal Parses and validates a {http|https}://{domain}(:{port})?{path}(?name=value(&name=value)*)? string into a Url.
             * @RecommendedUsage Call on cold paths when building a Url from a string or OCI Location header.
             * @UnrecommendedUsage Ignoring std::nullopt on malformed URLs or calling inside hot loops.
             * @Kind FactoryMethod
             * @Complexity O(L) where L is the raw URL string length
             */
            [[nodiscard]] static std::optional<Url> fromString(
                std::string_view rawUrl,
                Encoding encoding = Encoding::Utf8
            );

            void setHost(std::string newHost);
            void setPort(std::uint16_t newPort) noexcept;
            void setPath(std::string newPath);
            void setIsSecure(bool secure) noexcept;
            void setEncoding(Encoding newEncoding) noexcept;

            /**
             * @Goal Adds or updates an encoded query parameter key/value pair on the URL.
             * @RecommendedUsage Call when assembling query strings such as digest=sha256:... for final OCI uploads.
             * @UnrecommendedUsage Passing raw unvalidated control characters or expecting duplicate keys in std::map storage.
             * @Kind Action
             * @Complexity O(K + V) where K and V are key and value lengths
             */
            void addQueryParam(const std::string& key, const std::string& value);

            [[nodiscard]] const std::string& getHost() const noexcept;
            [[nodiscard]] std::uint16_t getPort() const noexcept;

            /**
             * @Goal Builds the normalized request path including any percent-encoded query parameters.
             * @RecommendedUsage Pass to underlying HTTP transport layer for request path targeting.
             * @UnrecommendedUsage Assuming empty queryParams omits '?' when path already contains one.
             * @Kind Query
             * @Complexity O(P + Q) where P is path length and Q is serialized query length
             */
            [[nodiscard]] std::string getPath() const;

            [[nodiscard]] std::string getQueryParam(const std::string& key) const;
            [[nodiscard]] bool getIsSecure() const noexcept;
            [[nodiscard]] Encoding getEncoding() const noexcept;

            /**
             * @Goal Formats the target host:port/normalized-path endpoint string.
             * @RecommendedUsage Use when logging or constructing transport connection endpoints.
             * @UnrecommendedUsage Treating getEndpoint() as a full URI with scheme.
             * @Kind Query
             * @Complexity O(H + P) where H is host length and P is path length
             */
            [[nodiscard]] std::string getEndpoint() const;

            /**
             * @Goal Formats the complete HTTP/HTTPS URL string including scheme, host, port, path, and query parameters.
             * @RecommendedUsage Use for serialization, diagnostics, or resolving target request URIs.
             * @UnrecommendedUsage Assuming default port 80/443 is omitted when port is explicitly stored as 80.
             * @Kind Query
             * @Complexity O(H + P + Q)
             */
            [[nodiscard]] std::string toString() const;
    };

} // namespace Systic::System::Net::RestClient::Request