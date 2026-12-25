#ifndef PATHD_SERVER_H
#define PATHD_SERVER_H

/// @file Server.h
/// @brief Binds the pathd Api to a cpp-httplib server: routes, CORS, limits,
///        JSON error bodies and request logging.

#include "Api.h"

#include <httplib.h>

#include <string>
#include <vector>

namespace pathd {

/// @brief HTTP-level settings.
struct ServerConfig {
    /// Origins allowed by CORS (exact match, e.g. "http://localhost:5173"); "*" allows any.
    std::vector<std::string> corsOrigins;
    /// Print one access-log line per request to stdout.
    bool logRequests = true;
};

/// @brief Register all routes and handlers on `server`.
/// `api` must outlive `server`.
void configureServer(httplib::Server& server, const Api& api, const ServerConfig& config);

}  // namespace pathd

#endif  // PATHD_SERVER_H
