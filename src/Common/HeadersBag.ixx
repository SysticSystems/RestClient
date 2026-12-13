module;

#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <utility>

export module Systic.System.Net.RestClient:Headers;

/**
 * @Goal Stores and manages HTTP header name-value pairs for requests and responses.
 * @RecommendedUsage Populate headers before dispatching requests or inspect headers on received responses.
 * @UnrecommendedUsage Do not rely on case-sensitive raw map iteration when looking up standard HTTP headers.
 */
export namespace Systic::System::Net::RestClient::Common {
    class HeadersBag {
    private:
        std::map<std::string, std::string> headers;

        /**
         * @Goal Sanitizes a header value by removing CR/LF and control characters.
         * @Kind Helper
         * @Complexity O(V) where V is the length of the header value
         */
        [[nodiscard]] static std::string sanitizeValue(std::string_view value) {
            std::string cleaned;
            cleaned.reserve(value.size());

            for (const unsigned char ch : value) {
                if (ch == '\r' || ch == '\n' || ch < 0x20 || ch == 0x7F) {
                    continue;
                }
                cleaned.push_back(static_cast<char>(ch));
            }
            return cleaned;
        }

        /**
         * @Goal Normalizes a header name to lowercase for consistent lookup and storage.
         * @Kind Helper
         * @Complexity O(K) where K is the length of the header name
         */
        [[nodiscard]] static std::string normalizeName(std::string_view name) {
            std::string normalized;
            normalized.reserve(name.size());

            for (const unsigned char ch : name) {
                if (ch == '\r' || ch == '\n' || ch < 0x20 || ch == 0x7F) {
                    continue;
                }
                if (ch >= 'A' && ch <= 'Z') {
                    normalized.push_back(static_cast<char>(ch - 'A' + 'a'));
                } else {
                    normalized.push_back(static_cast<char>(ch));
                }
            }
            return normalized;
        }

    public:
        HeadersBag() = default;
        ~HeadersBag() = default;

        /**
         * @Goal Adds or overwrites a header after sanitizing its name and value.
         * @Kind Action
         * @Complexity O(log H + V) where H is header count and V is value length
         */
        void addHeader(std::string_view name, std::string_view value) {
            std::string key = normalizeName(name);
            if (key.empty()) {
                return;
            }
            this->headers[std::move(key)] = sanitizeValue(value);
        }

        /**
         * @Goal Checks whether a header with the given name is present.
         * @Kind Query
         * @Complexity O(log H + K) where H is header count and K is name length
         */
        [[nodiscard]] bool hasHeader(std::string_view name) const {
            const std::string key = normalizeName(name);
            return !key.empty() && this->headers.contains(key);
        }

        /**
         * @Goal Retrieves the stored value for a header name, or an empty string if absent.
         * @Kind Getter
         * @Complexity O(log H + K) where H is header count and K is name length
         */
        [[nodiscard]] std::string getHeader(std::string_view name) const {
            const std::string key = normalizeName(name);
            if (key.empty()) {
                return {};
            }
            const auto it = this->headers.find(key);
            return (it != this->headers.end()) ? it->second : std::string{};
        }

        /**
         * @Goal Removes a header by name if present.
         * @Kind Action
         * @Complexity O(log H + K) where H is header count and K is name length
         */
        void removeHeader(std::string_view name) {
            const std::string key = normalizeName(name);
            if (!key.empty()) {
                this->headers.erase(key);
            }
        }

        /**
         * @Goal Returns the underlying map of stored headers.
         * @Kind Getter
         * @Complexity O(1)
         */
        [[nodiscard]] const std::map<std::string, std::string>& getRaw() const noexcept {
            return this->headers;
        }
    };
}