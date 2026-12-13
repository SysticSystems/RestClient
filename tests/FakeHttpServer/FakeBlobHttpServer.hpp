#pragma once

#ifndef CPPHTTPLIB_PAYLOAD_MAX_LENGTH
#define CPPHTTPLIB_PAYLOAD_MAX_LENGTH (1024ULL * 1024ULL * 1024ULL)
#endif

#include <httplib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>

namespace Systic::System::Net::RestClient::Test {

class FakeBlobHttpServer {
public:
    static constexpr const char* kValidToken = "Bearer test-token";
    static constexpr const char* kUserToken  = "Bearer user-token";
    static constexpr std::size_t kMaxPayloadBytes = 1024ULL * 1024ULL * 1024ULL; // 1 GiB
    static constexpr std::size_t kDefaultChunkBytes = 64u * 1024u;

    FakeBlobHttpServer() {
        registerRoutes();
    }

    ~FakeBlobHttpServer() {
        stop();
    }

    FakeBlobHttpServer(const FakeBlobHttpServer&) = delete;
    FakeBlobHttpServer& operator=(const FakeBlobHttpServer&) = delete;

    bool start() {
        if (thread_.joinable()) {
            return isRunning();
        }

        server_.set_payload_max_length(kMaxPayloadBytes);
        port_ = server_.bind_to_any_port("127.0.0.1");
        if (port_ <= 0) {
            port_ = 0;
            return false;
        }

        thread_ = std::thread([this]() { server_.listen_after_bind(); });
        server_.wait_until_ready();
        return server_.is_running();
    }

    void stop() {
        server_.stop();
        if (thread_.joinable()) {
            thread_.join();
        }
        port_ = 0;
    }

    [[nodiscard]] int getPort() const noexcept {
        return port_;
    }

    [[nodiscard]] bool isRunning() const {
        return server_.is_running();
    }

    [[nodiscard]] std::uint64_t requestCount() const noexcept {
        return requestCount_.load();
    }

    [[nodiscard]] std::uint64_t bytesReceived() const noexcept {
        return bytesReceived_.load();
    }

    void resetCounters() {
        requestCount_.store(0);
        bytesReceived_.store(0);
        flakyCount_.store(0);
        std::lock_guard<std::mutex> lock(mu_);
        lastMethod_.clear();
        lastPath_.clear();
        lastContentType_.clear();
        lastHeaders_.clear();
    }

    [[nodiscard]] std::string lastMethod() const {
        std::lock_guard<std::mutex> lock(mu_);
        return lastMethod_;
    }

    [[nodiscard]] std::string lastPath() const {
        std::lock_guard<std::mutex> lock(mu_);
        return lastPath_;
    }

    [[nodiscard]] std::string lastContentType() const {
        std::lock_guard<std::mutex> lock(mu_);
        return lastContentType_;
    }

    [[nodiscard]] std::string lastHeader(const std::string& name) const {
        std::lock_guard<std::mutex> lock(mu_);
        const auto it = lastHeaders_.find(name);
        return (it != lastHeaders_.end()) ? it->second : std::string{};
    }

    // Deterministic pattern generator: marker digit every 1024 bytes, 'A' elsewhere.
    static void fillPattern(char* dst, std::size_t len, std::uint64_t offset) noexcept {
        for (std::size_t i = 0; i < len; ++i) {
            const std::uint64_t pos = offset + i;
            if ((pos % 1024u) == 0u) {
                dst[i] = static_cast<char>('0' + ((pos / 1024u) % 10u));
            } else {
                dst[i] = 'A';
            }
        }
    }

    static bool verifyPattern(const char* data, std::size_t len, std::uint64_t offset) noexcept {
        for (std::size_t i = 0; i < len; ++i) {
            const std::uint64_t pos = offset + i;
            const char expected = ((pos % 1024u) == 0u)
                ? static_cast<char>('0' + ((pos / 1024u) % 10u))
                : 'A';
            if (data[i] != expected) {
                return false;
            }
        }
        return true;
    }

private:
    using Req = httplib::Request;
    using Res = httplib::Response;

    static std::uint64_t parseSizeParam(const Req& req, std::uint64_t fallbackBytes) {
        if (!req.has_param("size")) {
            return fallbackBytes;
        }
        const std::string raw = req.get_param_value("size");
        if (raw.empty()) {
            return fallbackBytes;
        }
        std::uint64_t val = 0;
        for (char c : raw) {
            if (c < '0' || c > '9') {
                return fallbackBytes;
            }
            val = val * 10u + static_cast<std::uint64_t>(c - '0');
        }
        return val;
    }

    void recordRequest(const Req& req) {
        ++requestCount_;
        bytesReceived_.fetch_add(static_cast<std::uint64_t>(req.body.size()));
        std::lock_guard<std::mutex> lock(mu_);
        lastMethod_ = req.method;
        lastPath_ = req.path;
        lastContentType_ = req.get_header_value("Content-Type");
        lastHeaders_.clear();
        for (const auto& [k, v] : req.headers) {
            lastHeaders_[k] = v;
        }
    }

    static bool checkAuth(const Req& req, Res& res) {
        if (!req.has_header("Authorization")) {
            res.status = 403;
            res.set_content(R"({"error":"access_denied"})", "application/json");
            return false;
        }
        const std::string auth = req.get_header_value("Authorization");
        if (auth == kValidToken || auth == kUserToken) {
            return true;
        }
        res.status = 401;
        res.set_header("WWW-Authenticate", "Bearer");
        res.set_content(R"({"error":"unauthorized"})", "application/json");
        return false;
    }

    void registerRoutes() {
        server_.set_exception_handler([](const Req&, Res& res, std::exception_ptr) {
            res.status = 500;
            res.set_content("unhandled exception", "text/plain");
        });

        // ---- PULL (GET): stream huge deterministic blob without buffering all in RAM ----
        // Example: /blob/huge?size=104857600 (100 MiB)
        auto handlePullBlob = [this](const Req& req, Res& res) {
            recordRequest(req);
            const std::uint64_t totalBytes = parseSizeParam(req, 16u * 1024u * 1024u);
            const std::size_t chunkCap = kDefaultChunkBytes;

            res.status = 200;
            res.set_header("Docker-Content-Length", std::to_string(totalBytes));
            res.set_content_provider(
                static_cast<std::size_t>(totalBytes),
                "application/octet-stream",
                [totalBytes, chunkCap](std::size_t offset, std::size_t length, httplib::DataSink& sink) -> bool {
                    if (static_cast<std::uint64_t>(offset) >= totalBytes) {
                        sink.done();
                        return true;
                    }
                    const std::uint64_t remaining = totalBytes - static_cast<std::uint64_t>(offset);
                    const std::size_t toSend = static_cast<std::size_t>(
                        std::min<std::uint64_t>({remaining, static_cast<std::uint64_t>(length), static_cast<std::uint64_t>(chunkCap)})
                    );
                    std::string buf(toSend, 'A');
                    fillPattern(buf.data(), toSend, static_cast<std::uint64_t>(offset));
                    return sink.write(buf.data(), toSend);
                }
            );
        };

        server_.Get("/blob/huge", handlePullBlob);
        server_.Get(R"(/v2/.+/blobs/sha256:[0-9a-fA-F]+)", handlePullBlob);

        // Truncated pull stream: declares large size, aborts early
        server_.Get("/blob/truncated", [this](const Req& req, Res& res) {
            recordRequest(req);
            const std::uint64_t declaredBytes = parseSizeParam(req, 10u * 1024u * 1024u);
            res.set_content_provider(
                static_cast<std::size_t>(declaredBytes),
                "application/octet-stream",
                [](std::size_t, std::size_t, httplib::DataSink& sink) -> bool {
                    sink.write("short", 5);
                    return false;
                }
            );
        });

        // Slow pull stream: paces chunks for progress / abort testing
        server_.Get("/blob/slow", [this](const Req& req, Res& res) {
            recordRequest(req);
            const std::uint64_t totalBytes = parseSizeParam(req, 1024u * 1024u);
            const int delayMs = req.has_param("delay_ms") ? std::stoi(req.get_param_value("delay_ms")) : 10;
            const std::size_t chunkCap = 32u * 1024u;

            res.set_content_provider(
                static_cast<std::size_t>(totalBytes),
                "application/octet-stream",
                [totalBytes, delayMs, chunkCap](std::size_t offset, std::size_t length, httplib::DataSink& sink) -> bool {
                    if (static_cast<std::uint64_t>(offset) >= totalBytes) {
                        sink.done();
                        return true;
                    }
                    if (delayMs > 0) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
                    }
                    const std::uint64_t remaining = totalBytes - static_cast<std::uint64_t>(offset);
                    const std::size_t toSend = static_cast<std::size_t>(
                        std::min<std::uint64_t>({remaining, static_cast<std::uint64_t>(length), static_cast<std::uint64_t>(chunkCap)})
                    );
                    std::string buf(toSend, 'A');
                    fillPattern(buf.data(), toSend, static_cast<std::uint64_t>(offset));
                    return sink.write(buf.data(), toSend);
                }
            );
        });

        // ---- PUSH (POST / PUT / PATCH): accept huge blob uploads ----
        auto handlePushStartOrUpload = [this](const Req& req, Res& res, int successStatus) {
            recordRequest(req);
            res.status = successStatus;
            res.set_header("Location", "/v2/test/repo/blobs/uploads/uuid-1234");
            res.set_header("Docker-Upload-UUID", "uuid-1234");
            res.set_header("Range", "0-" + std::to_string(req.body.size() > 0 ? req.body.size() - 1 : 0));
            res.set_content("received:" + std::to_string(req.body.size()), "text/plain");
        };

        server_.Post("/blob/upload", [handlePushStartOrUpload](const Req& req, Res& res) {
            handlePushStartOrUpload(req, res, 202);
        });
        server_.Post(R"(/v2/.+/blobs/uploads/?)", [handlePushStartOrUpload](const Req& req, Res& res) {
            handlePushStartOrUpload(req, res, 202);
        });

        server_.Patch("/blob/upload", [handlePushStartOrUpload](const Req& req, Res& res) {
            handlePushStartOrUpload(req, res, 202);
        });
        server_.Patch(R"(/v2/.+/blobs/uploads/.+)", [handlePushStartOrUpload](const Req& req, Res& res) {
            handlePushStartOrUpload(req, res, 202);
        });

        server_.Put("/blob/upload", [handlePushStartOrUpload](const Req& req, Res& res) {
            handlePushStartOrUpload(req, res, 201);
        });
        server_.Put(R"(/v2/.+/blobs/uploads/.+)", [handlePushStartOrUpload](const Req& req, Res& res) {
            handlePushStartOrUpload(req, res, 201);
        });

        // ---- Auth & retry endpoints ----
        server_.Post("/auth/blob/upload", [this](const Req& req, Res& res) {
            recordRequest(req);
            if (!checkAuth(req, res)) return;
            res.status = 202;
            res.set_header("Location", "/v2/test/repo/blobs/uploads/authed-1");
            res.set_content("accepted", "text/plain");
        });

        server_.Get("/auth/blob/huge", [this, handlePullBlob](const Req& req, Res& res) {
            if (!checkAuth(req, res)) {
                ++requestCount_;
                return;
            }
            handlePullBlob(req, res);
        });

        server_.Post("/flaky/upload", [this](const Req& req, Res& res) {
            recordRequest(req);
            const int failN = req.has_param("fail") ? std::stoi(req.get_param_value("fail")) : 2;
            if (flakyCount_.fetch_add(1) < failN) {
                res.status = 503;
                res.set_content("temporary failure", "text/plain");
                return;
            }
            res.status = 202;
            res.set_content("finally-accepted", "text/plain");
        });
    }

    httplib::Server server_;
    std::thread thread_;
    int port_ = 0;
    std::atomic<int> flakyCount_{0};
    std::atomic<std::uint64_t> requestCount_{0};
    std::atomic<std::uint64_t> bytesReceived_{0};

    mutable std::mutex mu_;
    std::string lastMethod_;
    std::string lastPath_;
    std::string lastContentType_;
    std::unordered_map<std::string, std::string> lastHeaders_;
};

} // namespace Systic::System::Net::RestClient::Test