#pragma once

#ifndef CPPHTTPLIB_PAYLOAD_MAX_LENGTH
#define CPPHTTPLIB_PAYLOAD_MAX_LENGTH (16ULL * 1024ULL * 1024ULL)
#endif

#include <httplib.h>

#include <atomic>
#include <cstdio>
#include <exception>
#include <mutex>
#include <string>
#include <thread>

namespace Systic::System::Net::RestClient::Test
{

class FakeHttpServer
{
public:
    static constexpr const char* kValidToken = "Bearer test-token";
    static constexpr const char* kUserToken  = "Bearer user-token"; // valid but not admin
    static constexpr std::size_t kMaxPayloadBytes = 16u * 1024u * 1024u;

    FakeHttpServer(const FakeHttpServer&) = delete;
    FakeHttpServer& operator=(const FakeHttpServer&) = delete;

    virtual ~FakeHttpServer()
    {
        shutdown();
    }

    bool start()
    {
        if (thread_.joinable())
        {
            return isRunning();
        }

        server_.set_payload_max_length(maxPayloadBytes_);
        port_ = server_.bind_to_any_port("127.0.0.1");
        if (port_ <= 0)
        {
            port_ = 0;
            return false;
        }

        thread_ = std::thread([this] { server_.listen_after_bind(); });
        server_.wait_until_ready();
        return server_.is_running();
    }

    void stop()
    {
        shutdown();
    }

    [[nodiscard]] std::string baseUrl() const
    {
        return "http://127.0.0.1:" + std::to_string(port_);
    }

    [[nodiscard]] int getPort() const noexcept
    {
        return port_;
    }

    [[nodiscard]] bool isRunning() const
    {
        return server_.is_running();
    }

    [[nodiscard]] int requestCount() const noexcept
    {
        return requestCount_.load();
    }

    virtual void resetCounters()
    {
        requestCount_.store(0);
    }

protected:
    using Req = httplib::Request;
    using Res = httplib::Response;

    explicit FakeHttpServer(std::size_t maxPayloadBytes = kMaxPayloadBytes)
        : maxPayloadBytes_(maxPayloadBytes)
    {
        installBaseHandlers();
    }

    // Call in derived destructors before derived members are destroyed so
    // in-flight handlers cannot access torn-down derived state.
    void shutdown()
    {
        server_.stop();
        if (thread_.joinable())
        {
            thread_.join();
        }
        port_ = 0;
    }

    httplib::Server& server() noexcept { return server_; }
    const httplib::Server& server() const noexcept { return server_; }

    // Subclasses implement this to register their route handlers.
    virtual void registerRoutes() = 0;

    // Optional hook called on every incoming request before routing.
    virtual void onBeforeRequest(const Req&, Res&) {}

    static std::string jsonEscape(const std::string& input)
    {
        std::string out;
        out.reserve(input.size());
        for (unsigned char uc : input)
        {
            switch (uc)
            {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b";  break;
                case '\f': out += "\\f";  break;
                case '\n': out += "\\n";  break;
                case '\r': out += "\\r";  break;
                case '\t': out += "\\t";  break;
                default:
                    if (uc < 0x20u)
                    {
                        char buf[7];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(uc));
                        out += buf;
                    }
                    else
                    {
                        out.push_back(static_cast<char>(uc));
                    }
                    break;
            }
        }
        return out;
    }

    // Returns true if authorized; otherwise populates statusOut and bodyOut.
    static bool evaluateAuth(const Req& req,
                             bool requireAdmin,
                             int& statusOut,
                             std::string& bodyOut,
                             const char* realm = nullptr)
    {
        if (!req.has_header("Authorization"))
        {
            statusOut = 403;
            bodyOut = R"({"error":"access_denied"})";
            return false;
        }

        const std::string auth = req.get_header_value("Authorization");
        if (auth == kValidToken)
        {
            return true;
        }
        if (auth == kUserToken)
        {
            if (!requireAdmin)
            {
                return true;
            }
            statusOut = 403;
            bodyOut = R"({"error":"insufficient_role"})";
            return false;
        }

        statusOut = 401;
        bodyOut = R"({"error":"unauthorized"})";
        (void)realm;
        return false;
    }

    static void applyAuthFailure(Res& res, int status, const std::string& body, const char* wwwAuthenticate = "Bearer")
    {
        if (status == 401 && wwwAuthenticate != nullptr)
        {
            res.set_header("WWW-Authenticate", wwwAuthenticate);
        }
        res.status = status;
        res.set_content(body, "application/json");
    }

private:
    void installBaseHandlers()
    {
        server_.set_pre_routing_handler([this](const Req& req, Res& res) {
            ++requestCount_;
            onBeforeRequest(req, res);
            return httplib::Server::HandlerResponse::Unhandled;
        });

        server_.set_exception_handler([](const Req&, Res& res, std::exception_ptr) {
            res.status = 500;
            res.set_content("unhandled exception", "text/plain");
        });
    }

    httplib::Server server_;
    std::thread thread_;
    std::size_t maxPayloadBytes_;
    int port_{0};
    std::atomic<int> requestCount_{0};
};

} // namespace Systic::System::Net::RestClient::Test