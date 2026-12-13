#pragma once

#include "FakeHttpServer.hpp"

#include <atomic>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace Systic::System::Net::RestClient::Test
{

class FakeDeletePatchHeadHttpServer final : public FakeHttpServer
{
public:
    FakeDeletePatchHeadHttpServer()
    {
        registerRoutes();
    }

    ~FakeDeletePatchHeadHttpServer() override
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

        // ---- echo: lets tests assert method, headers, and payload --------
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

        srv.Delete("/echo", [handleEcho](const Req& req, Res& res) {
            handleEcho(req, res, "DELETE");
        });
        srv.Patch("/echo", [handleEcho](const Req& req, Res& res) {
            handleEcho(req, res, "PATCH");
        });
        // cpp-httplib routes HEAD requests through Get handlers with req.method == "HEAD"
        srv.Get("/echo", [this, handleEcho](const Req& req, Res& res) {
            if (req.method == "HEAD")
            {
                recordRequest(req);
                res.status = 200;
                res.set_header("X-Echo-Method", "HEAD");
                res.set_header("X-Echo-Path", req.path);
                res.set_header("Content-Type", "application/json");
                return;
            }
            handleEcho(req, res, "GET");
        });

        // ---- DELETE routes -----------------------------------------------
        srv.Delete("/items/1", [this](const Req& req, Res& res) {
            recordRequest(req);
            res.status = 204;
        });

        srv.Delete("/items/with-body", [this](const Req& req, Res& res) {
            recordRequest(req);
            res.status = 200;
            res.set_content("deleted:" + req.body, "text/plain");
        });

        srv.Delete("/items/missing", [this](const Req& req, Res& res) {
            recordRequest(req);
            res.status = 404;
            res.set_content("not found", "text/plain");
        });

        // ---- PATCH routes ------------------------------------------------
        srv.Patch("/resource", [this](const Req& req, Res& res) {
            recordRequest(req);
            res.status = 200;
            res.set_content("patched:" + std::to_string(req.body.size()), "text/plain");
        });

        srv.Patch("/resource/accepted", [this](const Req& req, Res& res) {
            recordRequest(req);
            res.status = 202;
            res.set_header("Location", "/resource/status/1");
            res.set_content("accepted", "text/plain");
        });

        srv.Patch("/resource/no-content", [this](const Req& req, Res& res) {
            recordRequest(req);
            res.status = 204;
        });

        // ---- HEAD routes (registered via srv.Get in cpp-httplib) ---------
        srv.Get("/resource", [this](const Req& req, Res& res) {
            recordRequest(req);
            if (req.method == "HEAD")
            {
                res.status = 200;
                res.set_header("ETag", "\"v1-etag\"");
                res.set_header("Content-Length", "12");
                res.set_header("Content-Type", "application/octet-stream");
                return;
            }
            res.status = 200;
            res.set_content("0123456789ab", "application/octet-stream");
        });

        srv.Get("/resource/missing", [this](const Req& req, Res& res) {
            recordRequest(req);
            if (req.method == "HEAD")
            {
                res.status = 404;
                return;
            }
            res.status = 404;
            res.set_content("missing", "text/plain");
        });

        srv.Get("/resource/redirect", [this](const Req& req, Res& res) {
            recordRequest(req);
            res.status = 302;
            res.set_header("Location", "/resource");
        });

        // ---- auth --------------------------------------------------------
        srv.Delete("/auth/protected", [this](const Req& req, Res& res) {
            recordRequest(req);
            int status = 200;
            std::string errBody;
            if (!evaluateAuth(req, /*requireAdmin=*/true, status, errBody))
            {
                applyAuthFailure(res, status, errBody, R"(Bearer realm="oci")");
                return;
            }
            res.status = 204;
        });

        srv.Patch("/auth/protected", [this](const Req& req, Res& res) {
            recordRequest(req);
            int status = 200;
            std::string errBody;
            if (!evaluateAuth(req, /*requireAdmin=*/true, status, errBody))
            {
                applyAuthFailure(res, status, errBody, R"(Bearer realm="oci")");
                return;
            }
            res.status = 200;
            res.set_content(R"({"status":"patched","role":"admin"})", "application/json");
        });

        srv.Get("/auth/protected", [this](const Req& req, Res& res) {
            recordRequest(req);
            int status = 200;
            std::string errBody;
            if (!evaluateAuth(req, /*requireAdmin=*/true, status, errBody))
            {
                if (req.method == "HEAD")
                {
                    if (status == 401)
                    {
                        res.set_header("WWW-Authenticate", R"(Bearer realm="oci")");
                    }
                    res.status = status;
                    return;
                }
                applyAuthFailure(res, status, errBody, R"(Bearer realm="oci")");
                return;
            }
            res.status = 200;
            if (req.method == "HEAD")
            {
                res.set_header("X-Auth-Role", "admin");
                return;
            }
            res.set_content(R"({"status":"ok","role":"admin"})", "application/json");
        });

        // ---- retry testing ----------------------------------------------
        srv.Delete("/flaky", [this](const Req& req, Res& res) {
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
            res.status = 204;
        });

        srv.Patch("/flaky", [this](const Req& req, Res& res) {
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
            res.status = 200;
            res.set_content("finally-patched", "text/plain");
        });

        // ---- server-side exception -> 500 -------------------------------
        srv.Delete("/throws", [this](const Req& req, Res&) {
            recordRequest(req);
            throw std::runtime_error("boom");
        });

        srv.Patch("/throws", [this](const Req& req, Res&) {
            recordRequest(req);
            throw std::runtime_error("boom");
        });

        // ---- error handler -----------------------------------------------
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