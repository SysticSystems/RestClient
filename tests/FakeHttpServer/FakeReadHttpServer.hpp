#pragma once

#include "FakeHttpServer.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <thread>

namespace Systic::System::Net::RestClient::Test
{

class FakeReadHttpServer final : public FakeHttpServer
{
public:
    FakeReadHttpServer()
    {
        registerRoutes();
    }

    ~FakeReadHttpServer() override
    {
        shutdown();
    }

    void resetCounters() override
    {
        FakeHttpServer::resetCounters();
        flakyCount_.store(0);
    }

protected:
    void registerRoutes() override
    {
        auto& srv = server();

        // ---- basic verbs -------------------------------------------------
        srv.Get("/ping", [](const Req&, Res& res) {
            res.set_content("pong", "text/plain");
        });

        srv.Post("/items", [](const Req& req, Res& res) {
            res.status = 201;
            res.set_content("created:" + req.body, "text/plain");
        });

        srv.Put(R"(/items/(\d+))", [](const Req& req, Res& res) {
            res.set_content("updated:" + req.matches[1].str() + ":" + req.body, "text/plain");
        });

        srv.Delete(R"(/items/(\d+))", [](const Req&, Res& res) {
            res.status = 204;
        });

        // ---- echo: lets tests assert exactly what the client sent --------
        auto echo = [](const Req& req, Res& res) {
            std::string j = "{\"method\":\"" + req.method + "\",\"path\":\"" + req.path + "\",\"body\":\""
                          + jsonEscape(req.body) + "\",\"params\":{";
            bool first = true;
            for (const auto& [k, v] : req.params)
            {
                if (!first) j += ",";
                first = false;
                j += "\"" + jsonEscape(k) + "\":\"" + jsonEscape(v) + "\"";
            }
            j += "},\"headers\":{";
            first = true;
            for (const auto& [k, v] : req.headers)
            {
                if (!first) j += ",";
                first = false;
                j += "\"" + jsonEscape(k) + "\":\"" + jsonEscape(v) + "\"";
            }
            j += "}}";
            res.set_content(j, "application/json");
        };
        srv.Get("/echo", echo);
        srv.Post("/echo", echo);
        srv.Put("/echo", echo);

        srv.Get("/search", [](const Req& req, Res& res) {
            res.set_content("{\"tag\":\"" + jsonEscape(req.get_param_value("tag")) +
                            "\",\"arch\":\"" + jsonEscape(req.get_param_value("arch")) + "\"}",
                            "application/json");
        });

        // ---- auth --------------------------------------------------------
        srv.Get("/auth/protected", [](const Req& req, Res& res) {
            int status = 200;
            std::string errBody;
            if (!evaluateAuth(req, /*requireAdmin=*/false, status, errBody))
            {
                applyAuthFailure(res, status, errBody, "Bearer");
                return;
            }
            res.set_content("{\"user\":\"admin\"}", "application/json");
        });

        srv.Get("/auth/forbidden-role", [](const Req& req, Res& res) {
            int status = 200;
            std::string errBody;
            if (!evaluateAuth(req, /*requireAdmin=*/true, status, errBody))
            {
                applyAuthFailure(res, status, errBody, nullptr);
                return;
            }
            res.set_content("{\"ok\":true}", "application/json");
        });

        // ---- status codes ------------------------------------------------
        auto addStatus = [&srv](const char* path, int code, const char* body) {
            srv.Get(path, [code, body](const Req&, Res& res) {
                res.status = code;
                res.set_content(body, "text/plain");
            });
        };
        addStatus("/bad-request",   400, "bad request payload");
        addStatus("/unauthorized",  401, "unauthorized");
        addStatus("/forbidden",     403, "forbidden");
        addStatus("/not-found",     404, "missing resource");
        addStatus("/conflict",      409, "conflict");
        addStatus("/gone",          410, "gone");
        addStatus("/unprocessable", 422, "unprocessable entity");
        addStatus("/server-error",  500, "internal error");
        addStatus("/bad-gateway",   502, "bad gateway");
        addStatus("/unavailable",   503, "service unavailable");
        addStatus("/gateway-timeout", 504, "gateway timeout");

        srv.Post("/method-not-allowed", [](const Req&, Res& res) {
            res.status = 405;
            res.set_header("Allow", "GET");
            res.set_content("method not allowed", "text/plain");
        });

        srv.Get("/rate-limited", [](const Req&, Res& res) {
            res.status = 429;
            res.set_header("Retry-After", "2");
            res.set_content("slow down", "text/plain");
        });

        // ---- body / content edge cases ----------------------------------
        srv.Get("/empty-200", [](const Req&, Res& res) { res.status = 200; });
        srv.Get("/no-content", [](const Req&, Res& res) { res.status = 204; });
        srv.Get("/bad-json", [](const Req&, Res& res) { res.set_content("{\"a\": ", "application/json"); });
        srv.Get("/wrong-content-type", [](const Req&, Res& res) {
            res.set_content("{\"a\":1}", "text/html");
        });

        srv.Get("/blob", [](const Req&, Res& res) {
            std::string payload(256 * 1024, 'A');
            for (std::size_t i = 0; i < payload.size(); i += 1024)
            {
                payload[i] = static_cast<char>('0' + ((i / 1024) % 10));
            }
            res.set_content(std::move(payload), "application/octet-stream");
        });

        // ---- redirects ---------------------------------------------------
        srv.Get("/redirect", [](const Req&, Res& res) {
            res.status = 302;
            res.set_header("Location", "/ping");
        });
        srv.Get("/redirect-loop", [](const Req&, Res& res) {
            res.status = 302;
            res.set_header("Location", "/redirect-loop");
        });

        // ---- timing / transport failures --------------------------------
        srv.Get("/slow", [](const Req& req, Res& res) {
            const int ms = req.has_param("ms") ? std::stoi(req.get_param_value("ms")) : 1000;
            std::this_thread::sleep_for(std::chrono::milliseconds(ms));
            res.set_content("late", "text/plain");
        });

        srv.Get("/truncated", [](const Req&, Res& res) {
            res.set_content_provider(
                1000, "text/plain",
                [](std::size_t, std::size_t, httplib::DataSink& sink) {
                    sink.write("short", 5);
                    return false;
                });
        });

        // ---- retry testing ----------------------------------------------
        srv.Get("/flaky", [this](const Req& req, Res& res) {
            const int failN = req.has_param("fail") ? std::stoi(req.get_param_value("fail")) : 2;
            if (flakyCount_.fetch_add(1) < failN)
            {
                res.status = 503;
                res.set_content("try again", "text/plain");
                return;
            }
            res.set_content("finally", "text/plain");
        });

        // ---- server-side exception -> 500 -------------------------------
        srv.Get("/throws", [](const Req&, Res&) {
            throw std::runtime_error("boom");
        });
    }

private:
    std::atomic<int> flakyCount_{0};
};

} // namespace Systic::System::Net::RestClient::Test