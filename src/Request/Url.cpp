module;

#include <cstdint>
#include <map>
#include <optional>
#include <regex>
#include <string>
#include <string_view>
#include <utility>

module Systic.System.Net.RestClient;

namespace Systic::System::Net::RestClient::Request {

namespace {

    constexpr auto kRegexFlags =
        std::regex_constants::ECMAScript | std::regex_constants::optimize;

    // Validates scheme and splits authority+path+query from scheme
    const std::regex kSchemeRegex{R"(^(https?)://(.+)$)", kRegexFlags};

    // Validates non-empty authority, leading '/' path, and optional query payload
    const std::regex kStructureRegex{R"(^([^/?]+)(/[^?]*)(?:\?(.*))?$)", kRegexFlags};

    // Validates hostname labels and optional ":port" (empty port allowed, defaults to 80)
    const std::regex kAuthorityRegex{
        R"(^([A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*)(?::([0-9]*))?$)",
        kRegexFlags
    };

    // Validates each query entry strictly as name=value
    const std::regex kQueryPairRegex{R"(^([^=&?]+)=([^&?]*)$)", kRegexFlags};

    [[nodiscard]] std::optional<std::uint16_t> resolvePort(std::string_view portText) noexcept {
        if (portText.empty()) {
            return static_cast<std::uint16_t>(80);
        }
        if (portText.size() > 5) {
            return std::nullopt;
        }
        std::uint32_t portValue = 0;
        for (const char ch : portText) {
            if (ch < '0' || ch > '9') {
                return std::nullopt;
            }
            portValue = portValue * 10u + static_cast<std::uint32_t>(ch - '0');
            if (portValue == 0 || portValue > 65535u) {
                return std::nullopt;
            }
        }
        return static_cast<std::uint16_t>(portValue);
    }

} // namespace

/**
 * @Goal Ensures the stored path starts with a leading slash.
 * @Kind Helper
 * @Complexity O(P)
 */
std::string Url::normalizedPath() const {
    if (this->path.empty()) {
        return "/";
    }
    if (this->path.front() == '/') {
        return this->path;
    }
    return "/" + this->path;
}

/**
 * @Goal Percent encodes a URL component according to UTF 8 or strict ASCII encoding rules.
 * @Kind Helper
 * @Complexity O(V)
 */
std::string Url::encodeComponent(std::string_view value, Encoding enc) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string encoded;
    encoded.reserve(value.size() * 3);

    for (const unsigned char ch : value) {
        const bool isUnreserved =
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '-' || ch == '_' || ch == '.' || ch == '~';

        if (isUnreserved) {
            encoded.push_back(static_cast<char>(ch));
        } else if (enc == Encoding::Ascii && ch >= 0x80) {
            encoded.append("%3F");
        } else {
            encoded.push_back('%');
            encoded.push_back(hex[(ch >> 4) & 0x0F]);
            encoded.push_back(hex[ch & 0x0F]);
        }
    }
    return encoded;
}

/**
 * @Goal Decodes '+' and '%XX' sequences from a query parameter component.
 * @Kind Helper
 * @Complexity O(E)
 */
std::string Url::decodeComponent(std::string_view encoded) {
    std::string decoded;
    decoded.reserve(encoded.size());

    for (std::size_t i = 0; i < encoded.size(); ++i) {
        if (encoded[i] == '+') {
            decoded.push_back(' ');
        } else if (encoded[i] == '%' && i + 2 < encoded.size()) {
            auto hexVal = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
                if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
                return -1;
            };
            const int hi = hexVal(encoded[i + 1]);
            const int lo = hexVal(encoded[i + 2]);
            if (hi >= 0 && lo >= 0) {
                decoded.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
            decoded.push_back(encoded[i]);
        } else {
            decoded.push_back(encoded[i]);
        }
    }
    return decoded;
}

/**
 * @Goal Parses '&' separated name=value pairs into encoded queryParams entries.
 * @Kind Helper
 * @Complexity O(Q)
 */
void Url::parseQueryString(std::string_view queryPart) {
    std::size_t start = 0;
    while (start < queryPart.size()) {
        const std::size_t ampPos = queryPart.find('&', start);
        const std::string_view pairText = (ampPos == std::string_view::npos)
            ? queryPart.substr(start)
            : queryPart.substr(start, ampPos - start);

        const std::string pairStr{pairText};
        std::smatch pairMatch;
        if (std::regex_match(pairStr, pairMatch, kQueryPairRegex)) {
            this->addQueryParam(
                decodeComponent(pairMatch[1].str()),
                decodeComponent(pairMatch[2].str())
            );
        }

        if (ampPos == std::string_view::npos) {
            break;
        }
        start = ampPos + 1;
    }
}

/**
 * @Goal Constructs a Url from explicit components.
 * @Kind Constructor
 * @Complexity O(1)
 */
Url::Url(
    std::string host,
    std::uint16_t port,
    std::string path,
    bool isSecure,
    Encoding encoding
)
    : host(std::move(host))
    , port(port)
    , path(std::move(path))
    , isSecure(isSecure)
    , encoding(encoding) {}

/**
 * @Goal Parses and validates a {http|https}://{domain}(:{port})?{path}(?name=value(&name=value)*)? string into a Url.
 * @Kind FactoryMethod
 * @Complexity O(L)
 */
std::optional<Url> Url::fromString(std::string_view rawUrl, Encoding encoding) {
    const std::string input{rawUrl};
    std::smatch schemeMatch;
    if (!std::regex_match(input, schemeMatch, kSchemeRegex)) {
        return std::nullopt;
    }

    const std::string scheme = schemeMatch[1].str();
    const bool secure = (scheme == "https");
    const std::string rest = schemeMatch[2].str();

    std::smatch structureMatch;
    if (!std::regex_match(rest, structureMatch, kStructureRegex)) {
        return std::nullopt;
    }

    const std::string authority = structureMatch[1].str();
    const std::string pathPart = structureMatch[2].str();
    const bool hasQueryMarker = structureMatch[3].matched;
    const std::string queryPart = hasQueryMarker ? structureMatch[3].str() : std::string{};

    if (hasQueryMarker && queryPart.empty()) {
        return std::nullopt;
    }

    std::smatch authorityMatch;
    if (!std::regex_match(authority, authorityMatch, kAuthorityRegex)) {
        return std::nullopt;
    }

    const std::string domainPart = authorityMatch[1].str();
    const std::string portPart = authorityMatch[2].matched ? authorityMatch[2].str() : std::string{};

    auto parsedPort = resolvePort(portPart);
    if (!parsedPort.has_value()) {
        return std::nullopt;
    }

    if (hasQueryMarker) {
        std::size_t start = 0;
        while (start < queryPart.size()) {
            const std::size_t ampPos = queryPart.find('&', start);
            const std::string pairStr = (ampPos == std::string_view::npos)
                ? queryPart.substr(start)
                : queryPart.substr(start, ampPos - start);

            std::smatch pairMatch;
            if (!std::regex_match(pairStr, pairMatch, kQueryPairRegex)) {
                return std::nullopt;
            }
            if (ampPos == std::string_view::npos) {
                break;
            }
            start = ampPos + 1;
        }
    }

    Url url{
        domainPart,
        *parsedPort,
        pathPart,
        secure,
        encoding
    };

    if (!queryPart.empty()) {
        url.parseQueryString(queryPart);
    }

    return url;
}

/**
 * @Goal Updates the target hostname.
 * @Kind Action
 * @Complexity O(H)
 */
void Url::setHost(std::string newHost) {
    this->host = std::move(newHost);
}

/**
 * @Goal Updates the target TCP port.
 * @Kind Action
 * @Complexity O(1)
 */
void Url::setPort(std::uint16_t newPort) noexcept {
    this->port = newPort;
}

/**
 * @Goal Updates the target request path.
 * @Kind Action
 * @Complexity O(P)
 */
void Url::setPath(std::string newPath) {
    this->path = std::move(newPath);
}

/**
 * @Goal Toggles HTTPS (true) vs HTTP (false) scheme selection.
 * @Kind Action
 * @Complexity O(1)
 */
void Url::setIsSecure(bool secure) noexcept {
    this->isSecure = secure;
}

/**
 * @Goal Sets the URL component encoding mode (UTF 8 or ASCII).
 * @Kind Action
 * @Complexity O(1)
 */
void Url::setEncoding(Encoding newEncoding) noexcept {
    this->encoding = newEncoding;
}

/**
 * @Goal Adds or replaces an encoded query parameter entry.
 * @Kind Action
 * @Complexity O(K + V)
 */
void Url::addQueryParam(const std::string& key, const std::string& value) {
    this->queryParams[encodeComponent(key, this->encoding)] =
        encodeComponent(value, this->encoding);
}

/**
 * @Goal Returns the target hostname.
 * @Kind Query
 * @Complexity O(1)
 */
const std::string& Url::getHost() const noexcept {
    return this->host;
}

/**
 * @Goal Returns the target TCP port.
 * @Kind Query
 * @Complexity O(1)
 */
std::uint16_t Url::getPort() const noexcept {
    return this->port;
}

/**
 * @Goal Returns the normalized path appended with encoded query parameters.
 * @Kind Query
 * @Complexity O(P + Q)
 */
std::string Url::getPath() const {
    std::string fullPath = this->normalizedPath();
    if (!this->queryParams.empty()) {
        fullPath += (fullPath.find('?') == std::string::npos) ? '?' : '&';
        for (const auto& [key, value] : this->queryParams) {
            fullPath += key;
            fullPath += '=';
            fullPath += value;
            fullPath += '&';
        }
        fullPath.pop_back();
    }
    return fullPath;
}

/**
 * @Goal Retrieves an encoded query parameter value by raw key name.
 * @Kind Query
 * @Complexity O(log Q + K)
 */
std::string Url::getQueryParam(const std::string& key) const {
    const auto it = this->queryParams.find(encodeComponent(key, this->encoding));
    return (it != this->queryParams.end()) ? it->second : "";
}

/**
 * @Goal Returns whether HTTPS is enabled.
 * @Kind Query
 * @Complexity O(1)
 */
bool Url::getIsSecure() const noexcept {
    return this->isSecure;
}

/**
 * @Goal Returns the configured string encoding mode.
 * @Kind Query
 * @Complexity O(1)
 */
Encoding Url::getEncoding() const noexcept {
    return this->encoding;
}

/**
 * @Goal Formats host:port/normalized path.
 * @Kind Query
 * @Complexity O(H + P)
 */
std::string Url::getEndpoint() const {
    std::string endpoint;
    endpoint.reserve(this->host.size() + 1 + 5 + this->path.size() + 1);
    endpoint += this->host;
    endpoint += ':';
    endpoint += std::to_string(this->port);
    endpoint += this->normalizedPath();
    return endpoint;
}

/**
 * @Goal Formats the full http(s)://host:port/path?query string.
 * @Kind Query
 * @Complexity O(H + P + Q)
 */
std::string Url::toString() const {
    const std::string fullPath = this->getPath();
    std::string url;
    url.reserve(8 + this->host.size() + 1 + 5 + fullPath.size());
    url += this->isSecure ? "https://" : "http://";
    url += this->host;
    url += ':';
    url += std::to_string(this->port);
    url += fullPath;
    return url;
}

} // namespace Systic::System::Net::RestClient::Request