// End-to-end tests: the real httplib server on a random local port.

#include "Server.h"

#include <doctest/doctest.h>

#include <string>
#include <thread>

using pathd::Json;

namespace {

constexpr const char* kAllowedOrigin = "http://localhost:5173";

/// Runs a configured pathd server on 127.0.0.1:<free port> for one test.
class TestServer {
public:
    TestServer() : api_(pathd::ApiConfig{std::string(PF_SOURCE_DIR) + "/mazes"}) {
        pathd::configureServer(server_, api_, pathd::ServerConfig{{kAllowedOrigin}, /*logRequests=*/false});
        port_ = server_.bind_to_any_port("127.0.0.1");
        REQUIRE(port_ > 0);
        thread_ = std::thread([this] { server_.listen_after_bind(); });
        server_.wait_until_ready();
    }
    ~TestServer() {
        server_.stop();
        thread_.join();
    }
    TestServer(const TestServer&) = delete;
    TestServer& operator=(const TestServer&) = delete;

    httplib::Client client() const {
        httplib::Client c("127.0.0.1", port_);
        c.set_connection_timeout(5, 0);
        c.set_read_timeout(5, 0);
        return c;
    }

private:
    pathd::Api api_;
    httplib::Server server_;
    int port_ = 0;
    std::thread thread_;
};

std::string solveBody() {
    return Json{{"width", 5}, {"height", 5}, {"walls", Json::array({{1, 0}, {1, 1}, {1, 2}})},
                {"start", {0, 0}}, {"end", {4, 0}}, {"algorithm", "astar"}}
        .dump();
}

/// Error responses must be JSON objects with a non-empty "error" string.
void checkJsonError(const httplib::Result& res, int status) {
    REQUIRE(res);
    CHECK(res->status == status);
    CHECK(res->get_header_value("Content-Type") == "application/json");
    const Json body = Json::parse(res->body, nullptr, false);
    REQUIRE(body.is_object());
    CHECK_FALSE(body.value("error", "").empty());
}

}  // namespace

TEST_CASE("GET /api/health over HTTP") {
    TestServer server;
    auto client = server.client();
    const auto res = client.Get("/api/health");
    REQUIRE(res);
    CHECK(res->status == 200);
    CHECK(res->get_header_value("Content-Type") == "application/json");
    CHECK(res->get_header_value("X-Content-Type-Options") == "nosniff");
    CHECK(Json::parse(res->body)["status"] == "ok");
}

TEST_CASE("POST /api/solve and /api/compare over HTTP") {
    TestServer server;
    auto client = server.client();

    const auto solved = client.Post("/api/solve", solveBody(), "application/json");
    REQUIRE(solved);
    REQUIRE(solved->status == 200);
    const Json result = Json::parse(solved->body);
    CHECK(result["found"] == true);
    CHECK(result["stats"]["pathLength"] == 10);

    const auto compared = client.Post("/api/compare", solveBody(), "application/json");
    REQUIRE(compared);
    REQUIRE(compared->status == 200);
    CHECK(Json::parse(compared->body)["results"].size() == 4);

    const auto generated = client.Post("/api/maze/generate", R"({"width": 15, "height": 9, "seed": 3})", "application/json");
    REQUIRE(generated);
    CHECK(generated->status == 200);

    const auto mazes = client.Get("/api/mazes");
    REQUIRE(mazes);
    CHECK(mazes->status == 200);
    const auto maze = client.Get("/api/mazes/maze1");
    REQUIRE(maze);
    CHECK(maze->status == 200);
}

TEST_CASE("CORS: allowed origin is echoed, others are not") {
    TestServer server;
    auto client = server.client();

    const auto allowed = client.Get("/api/health", {{"Origin", kAllowedOrigin}});
    REQUIRE(allowed);
    CHECK(allowed->get_header_value("Access-Control-Allow-Origin") == kAllowedOrigin);
    CHECK(allowed->get_header_value("Vary") == "Origin");

    const auto other = client.Get("/api/health", {{"Origin", "http://evil.example"}});
    REQUIRE(other);
    CHECK(other->status == 200);
    CHECK_FALSE(other->has_header("Access-Control-Allow-Origin"));

    const auto preflight = client.Options("/api/solve", {{"Origin", kAllowedOrigin},
                                                        {"Access-Control-Request-Method", "POST"},
                                                        {"Access-Control-Request-Headers", "content-type"}});
    REQUIRE(preflight);
    CHECK(preflight->status == 204);
    CHECK(preflight->get_header_value("Access-Control-Allow-Origin") == kAllowedOrigin);
    CHECK(preflight->get_header_value("Access-Control-Allow-Methods").find("POST") != std::string::npos);
    CHECK(preflight->get_header_value("Access-Control-Allow-Headers") == "Content-Type");
}

TEST_CASE("a second server cannot bind a port that is already serving") {
    const pathd::Api api(pathd::ApiConfig{std::string(PF_SOURCE_DIR) + "/mazes"});
    httplib::Server first;
    pathd::configureServer(first, api, pathd::ServerConfig{{}, false});
    const int port = first.bind_to_any_port("127.0.0.1");
    REQUIRE(port > 0);
    std::thread thread([&] { first.listen_after_bind(); });
    first.wait_until_ready();

    httplib::Server second;
    pathd::configureServer(second, api, pathd::ServerConfig{{}, false});
    CHECK_FALSE(second.bind_to_port("127.0.0.1", port));

    first.stop();
    thread.join();
}

TEST_CASE("HTTP errors are JSON") {
    TestServer server;
    auto client = server.client();

    SUBCASE("invalid JSON body -> 400") {
        checkJsonError(client.Post("/api/solve", "{oops", "application/json"), 400);
    }
    SUBCASE("wrong content type -> 415") {
        checkJsonError(client.Post("/api/solve", solveBody(), "text/plain"), 415);
    }
    SUBCASE("unknown route -> 404") {
        checkJsonError(client.Get("/api/nope"), 404);
    }
    SUBCASE("unknown maze -> 404") {
        checkJsonError(client.Get("/api/mazes/does-not-exist"), 404);
    }
    SUBCASE("traversal attempt never succeeds") {
        const auto res = client.Get("/api/mazes/..%2F..%2FCMakeLists");
        REQUIRE(res);
        CHECK(res->status >= 400);
        checkJsonError(res, res->status);
    }
    SUBCASE("oversized body -> 413") {
        checkJsonError(client.Post("/api/solve", std::string(pathd::kMaxBodyBytes + 1, ' '), "application/json"),
                       413);
    }
}
