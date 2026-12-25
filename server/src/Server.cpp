#include "Server.h"

#include <algorithm>
#include <exception>
#include <iostream>
#include <mutex>
#include <sstream>

namespace pathd {
namespace {

constexpr int kTimeoutSeconds = 5;

void send(httplib::Response& res, const Response& response) {
    res.status = response.status;
    res.set_content(response.body.dump(), "application/json");
}

void sendError(httplib::Response& res, int status, const std::string& message) {
    send(res, Response{status, Json{{"error", message}}});
}

/// POST handlers only accept JSON bodies.
bool requireJson(const httplib::Request& req, httplib::Response& res) {
    const std::string type = req.get_header_value("Content-Type");
    if (type.rfind("application/json", 0) != 0) {
        sendError(res, 415, "Content-Type must be application/json");
        return false;
    }
    return true;
}

}  // namespace

void configureServer(httplib::Server& server, const Api& api, const ServerConfig& config) {
    // httplib's default enables SO_REUSEPORT (POSIX) / SO_REUSEADDR (Windows), both of
    // which let a second process bind a port that is already serving. Make a busy port
    // a hard bind error instead, while still allowing quick restarts on POSIX.
    server.set_socket_options([](socket_t sock) {
        int yes = 1;
#ifdef _WIN32
        setsockopt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&yes),
                   static_cast<int>(sizeof(yes)));
#else
        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, static_cast<socklen_t>(sizeof(yes)));
#endif
    });

    server.set_payload_max_length(kMaxBodyBytes);
    server.set_read_timeout(kTimeoutSeconds, 0);
    server.set_write_timeout(kTimeoutSeconds, 0);

    // --- Routes ------------------------------------------------------------
    server.Get("/api/health", [&api](const httplib::Request&, httplib::Response& res) {
        send(res, api.health());
    });
    server.Get("/api/algorithms", [&api](const httplib::Request&, httplib::Response& res) {
        send(res, api.algorithms());
    });
    server.Get("/api/mazes", [&api](const httplib::Request&, httplib::Response& res) {
        send(res, api.listMazes());
    });
    server.Get(R"(/api/mazes/([^/]+))", [&api](const httplib::Request& req, httplib::Response& res) {
        send(res, api.getMaze(req.matches[1].str()));
    });
    server.Post("/api/solve", [&api](const httplib::Request& req, httplib::Response& res) {
        if (requireJson(req, res)) send(res, api.solve(req.body));
    });
    server.Post("/api/compare", [&api](const httplib::Request& req, httplib::Response& res) {
        if (requireJson(req, res)) send(res, api.compare(req.body));
    });
    server.Post("/api/maze/generate", [&api](const httplib::Request& req, httplib::Response& res) {
        if (requireJson(req, res)) send(res, api.generateMaze(req.body));
    });

    // CORS preflight for any API path.
    server.Options(R"(/api/.*)", [](const httplib::Request&, httplib::Response& res) {
        res.status = 204;
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.set_header("Access-Control-Max-Age", "600");
    });

    // --- Cross-cutting behaviour ---------------------------------------------
    // Headers added to every response, including errors.
    server.set_post_routing_handler([origins = config.corsOrigins](const httplib::Request& req,
                                                                   httplib::Response& res) {
        res.set_header("X-Content-Type-Options", "nosniff");
        const std::string origin = req.get_header_value("Origin");
        if (origin.empty()) return;
        const bool any = std::find(origins.begin(), origins.end(), "*") != origins.end();
        if (any || std::find(origins.begin(), origins.end(), origin) != origins.end()) {
            res.set_header("Access-Control-Allow-Origin", any ? "*" : origin);
            res.set_header("Vary", "Origin");
        }
    });

    // Unknown routes, oversized payloads, etc.: give every error a JSON body.
    server.set_error_handler([](const httplib::Request&, httplib::Response& res) {
        if (!res.body.empty()) return;
        const char* message = res.status == 404   ? "Not found"
                              : res.status == 413 ? "Request body too large"
                              : res.status == 405 ? "Method not allowed"
                                                  : httplib::status_message(res.status);
        sendError(res, res.status, message);
    });

    server.set_exception_handler([](const httplib::Request&, httplib::Response& res, std::exception_ptr ep) {
        try {
            if (ep) std::rethrow_exception(ep);
        } catch (const std::exception& e) {
            std::cerr << "pathd: unhandled exception: " << e.what() << std::endl;
        } catch (...) {
            std::cerr << "pathd: unhandled non-standard exception" << std::endl;
        }
        sendError(res, 500, "Internal server error");
    });

    if (config.logRequests) {
        server.set_logger([](const httplib::Request& req, const httplib::Response& res) {
            static std::mutex mutex;
            std::ostringstream line;
            line << req.remote_addr << ' ' << req.method << ' ' << req.path << ' ' << res.status << ' '
                 << res.body.size() << "B\n";
            const std::lock_guard<std::mutex> lock(mutex);
            std::cout << line.str() << std::flush;
        });
    }
}

}  // namespace pathd
