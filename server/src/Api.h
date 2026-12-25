#ifndef PATHD_API_H
#define PATHD_API_H

/// @file Api.h
/// @brief Transport-independent request handling for the pathd JSON API.
///
/// Every handler takes already-extracted request data (raw body text, path
/// parameters) and returns a status code plus a JSON body. Nothing here knows
/// about sockets or HTTP, so the whole API is unit-testable in-process.
///
/// Wire formats (all coordinates are `[x, y]` arrays):
///   Grid:   {"width", "height", "walls": [[x,y],...], "start": [x,y], "end": [x,y]}
///   Result: {"algorithm", "found", "visited": [[x,y],...], "path": [[x,y],...],
///            "stats": {"visitedCount", "pathLength", "elapsedMs"}}
///   Error:  {"error": "human-readable reason"}

#include "pathcore/Grid.h"
#include "pathcore/Search.h"

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>

namespace pathd {

using Json = nlohmann::json;

/// @brief Limits applied to API requests.
inline constexpr int kMinApiDimension = 2;
inline constexpr int kMaxApiDimension = 200;
inline constexpr int kMinGeneratedDimension = 5;
/// @brief Maximum accepted request body, in bytes (a full 200x200 wall list is ~400 KB).
inline constexpr std::size_t kMaxBodyBytes = 2 * 1024 * 1024;

/// @brief A handler's answer: HTTP status code and JSON body.
struct Response {
    int status = 200;
    Json body;
};

/// @brief Static configuration for the API.
struct ApiConfig {
    std::string mazesDir;  ///< Directory of *.txt maze files served by /api/mazes.
};

/// @brief The pathd API. Handlers are const and thread-safe.
class Api {
public:
    explicit Api(ApiConfig config);

    /// GET /api/health -> {"status": "ok", "service": "pathd", "version"}
    [[nodiscard]] Response health() const;
    /// GET /api/algorithms -> [{"id", "name", "optimal", "description"}]
    [[nodiscard]] Response algorithms() const;
    /// POST /api/solve, body: Grid + {"algorithm": id} -> Result
    [[nodiscard]] Response solve(std::string_view body) const;
    /// POST /api/compare, body: Grid -> {"results": [Result, ...]} for every algorithm
    [[nodiscard]] Response compare(std::string_view body) const;
    /// GET /api/mazes -> {"mazes": [{"name", "width", "height"}]}
    [[nodiscard]] Response listMazes() const;
    /// GET /api/mazes/{name} -> Grid (+ "name")
    [[nodiscard]] Response getMaze(std::string_view name) const;
    /// POST /api/maze/generate, body: {"width", "height", "seed"?, "loops"?} -> Grid + {"seed", "loops"}
    [[nodiscard]] Response generateMaze(std::string_view body) const;

private:
    ApiConfig config_;
};

/// @brief Serialize a grid to the Grid wire format.
[[nodiscard]] Json gridToJson(const pathcore::Grid& grid);
/// @brief Serialize a search result to the Result wire format.
[[nodiscard]] Json resultToJson(pathcore::Algorithm algorithm, const pathcore::SearchResult& result);

/// @brief True if `name` is an acceptable maze name: 1-64 chars of [A-Za-z0-9_-].
///        Keeps lookups inside the mazes directory (no separators, dots or "..").
[[nodiscard]] bool isValidMazeName(std::string_view name) noexcept;

}  // namespace pathd

#endif  // PATHD_API_H
