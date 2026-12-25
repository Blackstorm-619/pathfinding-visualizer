/// @file main.cpp
/// @brief pathd entry point: parse options, start the HTTP server, stop on Ctrl+C.

#include "Api.h"
#include "Server.h"

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#ifndef PF_DEFAULT_MAZES_DIR
#define PF_DEFAULT_MAZES_DIR "mazes"
#endif

namespace {

constexpr int kExitOk = 0;
constexpr int kExitError = 1;
constexpr int kExitUsage = 2;

struct Options {
    std::string host = "127.0.0.1";
    int port = 8080;
    std::optional<std::string> mazesDir;
    std::vector<std::string> corsOrigins;
    bool quiet = false;
    bool help = false;
};

void printUsage(std::ostream& out) {
    out << "Usage: pathd [--host HOST] [--port PORT] [--mazes-dir DIR] [--cors-origin ORIGIN]... [--quiet]\n"
        << "  --host HOST           Interface to bind (default 127.0.0.1; use 0.0.0.0 to expose)\n"
        << "  --port PORT           TCP port, 0-65535 (default 8080; 0 picks a free port)\n"
        << "  --mazes-dir DIR       Directory of *.txt mazes for /api/mazes\n"
        << "                        (default ./mazes if present, else the repo copy)\n"
        << "  --cors-origin ORIGIN  Allowed browser origin; repeatable, '*' allows any\n"
        << "                        (default http://localhost:5173 and http://127.0.0.1:5173)\n"
        << "  --quiet               Don't log requests\n"
        << "  -h, --help            Show this help\n";
}

std::optional<int> parsePort(const std::string& text) {
    if (text.empty()) return std::nullopt;
    char* end = nullptr;
    errno = 0;
    const long value = std::strtol(text.c_str(), &end, 10);
    if (*end != '\0' || errno == ERANGE || value < 0 || value > 65535) return std::nullopt;
    return static_cast<int>(value);
}

std::optional<Options> parseArgs(int argc, char* argv[]) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        const auto value = [&]() -> std::optional<std::string> {
            if (i + 1 >= argc) {
                std::cerr << "Error: " << arg << " needs a value\n";
                return std::nullopt;
            }
            return std::string(argv[++i]);
        };

        if (arg == "-h" || arg == "--help") {
            options.help = true;
        } else if (arg == "--quiet") {
            options.quiet = true;
        } else if (arg == "--host") {
            const auto v = value();
            if (!v || v->empty()) return std::nullopt;
            options.host = *v;
        } else if (arg == "--port") {
            const auto v = value();
            if (!v) return std::nullopt;
            const auto port = parsePort(*v);
            if (!port) {
                std::cerr << "Error: invalid port '" << *v << "'\n";
                return std::nullopt;
            }
            options.port = *port;
        } else if (arg == "--mazes-dir") {
            const auto v = value();
            if (!v) return std::nullopt;
            options.mazesDir = *v;
        } else if (arg == "--cors-origin") {
            const auto v = value();
            if (!v || v->empty()) return std::nullopt;
            options.corsOrigins.push_back(*v);
        } else {
            std::cerr << "Error: unknown argument '" << arg << "'\n";
            return std::nullopt;
        }
    }
    if (options.corsOrigins.empty()) {
        options.corsOrigins = {"http://localhost:5173", "http://127.0.0.1:5173"};
    }
    return options;
}

std::string resolveMazesDir(const Options& options) {
    if (options.mazesDir) return *options.mazesDir;
    std::error_code ec;
    if (std::filesystem::is_directory("mazes", ec)) return "mazes";
    return PF_DEFAULT_MAZES_DIR;
}

std::atomic<httplib::Server*> g_server{nullptr};

extern "C" void onSignal(int) {
    if (httplib::Server* server = g_server.load()) server->stop();
}

}  // namespace

int main(int argc, char* argv[]) {
    const std::optional<Options> options = parseArgs(argc, argv);
    if (!options) {
        printUsage(std::cerr);
        return kExitUsage;
    }
    if (options->help) {
        printUsage(std::cout);
        return kExitOk;
    }

    const std::string mazesDir = resolveMazesDir(*options);
    std::error_code ec;
    if (!std::filesystem::is_directory(mazesDir, ec)) {
        std::cerr << "Warning: mazes directory '" << mazesDir << "' not found; /api/mazes will be empty\n";
    }

    const pathd::Api api(pathd::ApiConfig{mazesDir});
    httplib::Server server;
    pathd::configureServer(server, api, pathd::ServerConfig{options->corsOrigins, !options->quiet});

    int port = options->port;
    if (port == 0) {
        port = server.bind_to_any_port(options->host);
        if (port < 0) port = 0;
    } else if (!server.bind_to_port(options->host, port)) {
        port = 0;
    }
    if (port == 0) {
        std::cerr << "Error: could not bind to " << options->host << ':' << options->port
                  << " (address in use or not permitted?)\n";
        return kExitError;
    }

    g_server.store(&server);
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    std::cout << "pathd listening on http://" << options->host << ':' << port << '\n'
              << "  mazes dir:    " << mazesDir << '\n'
              << "  CORS origins: ";
    for (std::size_t i = 0; i < options->corsOrigins.size(); ++i) {
        std::cout << (i ? ", " : "") << options->corsOrigins[i];
    }
    std::cout << "\nPress Ctrl+C to stop." << std::endl;

    const bool ok = server.listen_after_bind();
    g_server.store(nullptr);
    std::cout << "pathd stopped." << std::endl;
    return ok ? kExitOk : kExitError;
}
