#pragma once

#include "FakeHttpServer.hpp"

#include <atomic>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace Systic::System::Net::RestClient::Test
{

class FakePostPutHttpServer final : public FakeHttpServer
{
public:
    FakePostPutHttpServer()
    {
        registerRoutes();
    }

    ~FakePostPutHttpServer() override
    {
        shutdown();
    }

    void resetCounters() override
    {
        FakeHttpServer::resetCounters();
        flakyAttempts_.store(0);
        std::lock_guard<std::mutex> lock(mu_);
        lastMethod_.clear();
        lastPath_.clear();
        lastBody_.clear();
        lastContentType_.clear();
        lastHeaders_.clear();
    }

    [[nodiscard]] std::string lastMethod() const
    {
        std::lock_guard<std::mutex> lock(mu_);
        return lastMethod_;
    }

    [[nodiscard]] std::string lastPath() const
    {
        std::lock_guard<std::mutex> lock(mu_);
        return lastPath_;
    }

    [[nodiscard]] std::string lastBody() const
    {
        std::lock_guard<std::mutex> lock(mu_);
        return lastBody_;
    }

    [[nodiscard]] std::string lastContentType() const
    {
        std::lock_guard<std::mutex> lock(mu_);
        return lastContentType_;
    }

protected:
    void recordRequest(const Req& req)
    {
        std::lock_guard<std::mutex> lock(mu_);
        lastMethod_ = req.method;
        lastPath_ = req.path;
        lastBody_ = req.body;
        lastContentType_ = req.get_header_value("Content-Type");
        lastHeaders_.clear();
        for (const auto& [k, v] : req.headers)
        {
            lastHeaders_[k] = v;
        }
    }

    void registerRoutes() override
    {
        auto& srv = server();

        auto handleEcho = [this](const Req& req, Res& res, const char* method) {
            recordRequest(req);
            std::string json = "{";
            json += "\"method\":\"" + std::string(method) + "\",";
            json += "\"path\":\"" + jsonEscape(req.path) + "\",";
            json += "\"content_type\":\"" + jsonEscape(req.get_header_value("Content-Type")) + "\",";
            json += "\"body_size\":" + std::to_string(req.body.size()) + ",";
            json += "\"body\":\"" + jsonEscape(req.body) + "\"";
            json += "}";
            res.status = 200;
            res.set_content(json, "application/json");
        };

        srv.Post("/echo", [handleEcho](const Req& req, Res& res) {
            handleEcho(req, res, "POST");
        });
        srv.Put("/echo", [handleEcho](const Req& req, Res& res) {
            handleEcho(req, res, "PUT");
        });

        srv.Post("/create", [this](const Req& req, Res& res) {
            recordRequest(req);
            res.status = 201;
            res.set_header("Location", "/items/1");
            res.set_content(
                req.body,
                req.has_header("Content-Type") ? req.get_header_value("Content-Type") : "application/octet-stream"
            );
        });

        srv.Put("/resource", [this](const Req& req, Res& res) {
            recordRequest(req);
            res.status = 200;
            res.set_content("updated:" + std::to_string(req.body.size()), "text/plain");
        });

        srv.Post("/auth/protected", [this](const Req& req, Res& res) {
            recordRequest(req);
            int status = 200;
            std::string errBody;
            if (!evaluateAuth(req, /*requireAdmin=*/true, status, errBody))
            {
                applyAuthFailure(res, status, errBody, R"(Bearer realm="oci")");
                return;
            }
            res.status = 201;
            res.set_content(R"({"status":"created","role":"admin"})", "application/json");
        });

        srv.Put("/auth/protected", [this](const Req& req, Res& res) {
            recordRequest(req);
            int status = 200;
            std::string errBody;
            if (!evaluateAuth(req, /*requireAdmin=*/true, status, errBody))
            {
                applyAuthFailure(res, status, errBody, R"(Bearer realm="oci")");
                return;
            }
            res.status = 200;
            res.set_content(R"({"status":"updated","role":"admin"})", "application/json");
        });

        srv.Post("/flaky", [this](const Req& req, Res& res) {
            recordRequest(req);
            int failCount = 2;
            if (req.has_param("fail"))
            {
                failCount = std::stoi(req.get_param_value("fail"));
            }
            const int attempt = ++flakyAttempts_;
            if (attempt <= failCount)
            {
                res.status = 503;
                res.set_content("temporary failure", "text/plain");
                return;
            }
            res.status = 201;
            res.set_content("finally-created", "text/plain");
        });

        srv.Post("/throws", [this](const Req& req, Res&) {
            recordRequest(req);
            throw std::runtime_error("boom");
        });

        srv.set_error_handler([](const Req& req, Res& res) {
            if (res.status == 404 && req.path.rfind("/v2/", 0) == 0)
            {
                res.set_content(
                    R"({"errors":[{"code":"NAME_UNKNOWN"}]})",
                    "application/vnd.oci.image.manifest.v1+json"
                );
            }
        });
    }

private:
    std::atomic<int> flakyAttempts_{0};

    mutable std::mutex mu_;
    std::string lastMethod_;
    std::string lastPath_;
    std::string lastBody_;
    std::string lastContentType_;
    std::unordered_map<std::string, std::string> lastHeaders_;
};

} // namespace Systic::System::Net::RestClient::Test