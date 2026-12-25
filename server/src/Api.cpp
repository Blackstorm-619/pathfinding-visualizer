#include "Api.h"

#include "pathcore/MazeGenerator.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <random>
#include <utility>
#include <vector>

#ifndef PATHD_VERSION
#define PATHD_VERSION "0.0.0"
#endif

namespace pathd {
namespace {

namespace fs = std::filesystem;
using pathcore::Algorithm;
using pathcore::Grid;
using pathcore::Point;

constexpr double kDefaultLoops = 0.1;
constexpr std::size_t kMaxListedMazes = 200;

/// Thrown inside handlers to produce an error response; caught by guarded().
struct ApiError {
    int status;
    std::string message;
};

[[noreturn]] void fail(int status, std::string message) { throw ApiError{status, std::move(message)}; }
[[noreturn]] void badRequest(std::string message) { fail(400, std::move(message)); }

/// Run a handler, turning ApiError into a JSON error response.
template <typename Handler>
Response guarded(Handler&& handler) {
    try {
        return handler();
    } catch (const ApiError& e) {
        return Response{e.status, Json{{"error", e.message}}};
    }
}

Json parseBody(std::string_view body) {
    if (body.size() > kMaxBodyBytes) fail(413, "Request body too large");
    Json json = Json::parse(body.begin(), body.end(), nullptr, /*allow_exceptions=*/false);
    if (json.is_discarded()) badRequest("Request body is not valid JSON");
    if (!json.is_object()) badRequest("Request body must be a JSON object");
    return json;
}

const Json& requireField(const Json& object, const char* name) {
    const auto it = object.find(name);
    if (it == object.end()) badRequest(std::string("Missing field '") + name + "'");
    return *it;
}

/// Read an integer in [lo, hi]; `what` names the value in error messages.
std::int64_t readInt(const Json& value, const std::string& what, std::int64_t lo, std::int64_t hi) {
    if (!value.is_number_integer()) badRequest("'" + what + "' must be an integer");
    const std::string range =
        "'" + what + "' must be between " + std::to_string(lo) + " and " + std::to_string(hi);
    // nlohmann/json stores non-negative integers parsed from text as unsigned:
    // both bounds must be checked on this branch too.
    if (value.is_number_unsigned()) {
        const auto u = value.get<std::uint64_t>();
        if (u > static_cast<std::uint64_t>(hi) || static_cast<std::int64_t>(u) < lo) badRequest(range);
        return static_cast<std::int64_t>(u);
    }
    const auto v = value.get<std::int64_t>();
    if (v < lo || v > hi) badRequest(range);
    return v;
}

int readDimension(const Json& body, const char* name, int lo, int hi) {
    return static_cast<int>(readInt(requireField(body, name), name, lo, hi));
}

/// Read an `[x, y]` pair that must lie inside `grid`.
Point readPoint(const Json& value, const std::string& what, const Grid& grid) {
    if (!value.is_array() || value.size() != 2) badRequest("'" + what + "' must be an [x, y] array");
    if (!value[0].is_number_integer() || !value[1].is_number_integer()) {
        badRequest("'" + what + "' must contain two integers");
    }
    const Point p{static_cast<int>(readInt(value[0], what + "[0]", 0, grid.width() - 1)),
                  static_cast<int>(readInt(value[1], what + "[1]", 0, grid.height() - 1))};
    return p;
}

/// Build a Grid from a request body in the Grid wire format.
/// "walls" is optional; markers take precedence over walls in the same cell.
Grid gridFromRequest(const Json& body) {
    const int width = readDimension(body, "width", kMinApiDimension, kMaxApiDimension);
    const int height = readDimension(body, "height", kMinApiDimension, kMaxApiDimension);
    Grid grid(width, height);

    if (const auto it = body.find("walls"); it != body.end()) {
        if (!it->is_array()) badRequest("'walls' must be an array of [x, y] pairs");
        if (it->size() > grid.cellCount()) badRequest("'walls' has more entries than the grid has cells");
        for (std::size_t i = 0; i < it->size(); ++i) {
            grid.setWall(readPoint((*it)[i], "walls[" + std::to_string(i) + "]", grid), true);
        }
    }

    const Point start = readPoint(requireField(body, "start"), "start", grid);
    const Point end = readPoint(requireField(body, "end"), "end", grid);
    if (start == end) badRequest("'start' and 'end' must be different cells");
    grid.setStart(start);
    grid.setEnd(end);
    return grid;
}

Json pointsToJson(const std::vector<Point>& points) {
    Json array = Json::array();
    array.get_ref<Json::array_t&>().reserve(points.size());
    for (const Point p : points) array.push_back(Json::array({p.x, p.y}));
    return array;
}

Json pointToJson(Point p) { return Json::array({p.x, p.y}); }

bool fitsApiLimits(const Grid& grid) {
    return grid.width() >= kMinApiDimension && grid.width() <= kMaxApiDimension &&
           grid.height() >= kMinApiDimension && grid.height() <= kMaxApiDimension;
}

std::string_view describe(Algorithm a) {
    switch (a) {
        case Algorithm::Dijkstra: return "Expands cells in order of distance from the start. Always optimal.";
        case Algorithm::AStar:    return "Dijkstra guided by a Manhattan-distance heuristic. Optimal, explores far less.";
        case Algorithm::BFS:      return "Explores layer by layer. Optimal on unweighted grids.";
        case Algorithm::DFS:      return "Follows one branch as deep as possible. Finds a path, rarely the shortest.";
    }
    return "";
}

}  // namespace

Api::Api(ApiConfig config) : config_(std::move(config)) {}

Response Api::health() const {
    return Response{200, Json{{"status", "ok"}, {"service", "pathd"}, {"version", PATHD_VERSION}}};
}

Response Api::algorithms() const {
    Json list = Json::array();
    for (const Algorithm a : pathcore::kAllAlgorithms) {
        list.push_back(Json{{"id", pathcore::toId(a)},
                            {"name", pathcore::displayName(a)},
                            {"optimal", a != Algorithm::DFS},
                            {"description", describe(a)}});
    }
    return Response{200, list};
}

Response Api::solve(std::string_view body) const {
    return guarded([&] {
        const Json request = parseBody(body);
        const Json& id = requireField(request, "algorithm");
        if (!id.is_string()) badRequest("'algorithm' must be a string");
        const auto algorithm = pathcore::parseAlgorithm(id.get<std::string>());
        if (!algorithm) {
            badRequest("Unknown algorithm '" + id.get<std::string>() +
                       "' (expected one of: dijkstra, astar, bfs, dfs)");
        }
        const Grid grid = gridFromRequest(request);
        return Response{200, resultToJson(*algorithm, pathcore::solve(grid, *algorithm))};
    });
}

Response Api::compare(std::string_view body) const {
    return guarded([&] {
        const Grid grid = gridFromRequest(parseBody(body));
        Json results = Json::array();
        for (const Algorithm a : pathcore::kAllAlgorithms) {
            results.push_back(resultToJson(a, pathcore::solve(grid, a)));
        }
        return Response{200, Json{{"results", std::move(results)}}};
    });
}

Response Api::listMazes() const {
    Json mazes = Json::array();
    std::vector<fs::path> files;
    std::error_code ec;
    for (fs::directory_iterator it(config_.mazesDir, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path& path = it->path();
        if (it->is_regular_file(ec) && path.extension() == ".txt" && isValidMazeName(path.stem().string())) {
            files.push_back(path);
        }
    }
    std::sort(files.begin(), files.end());
    if (files.size() > kMaxListedMazes) files.resize(kMaxListedMazes);

    for (const fs::path& path : files) {
        const auto grid = Grid::loadFile(path.string());
        if (!grid || !fitsApiLimits(*grid)) continue;  // skip unusable files
        mazes.push_back(Json{{"name", path.stem().string()}, {"width", grid->width()}, {"height", grid->height()}});
    }
    return Response{200, Json{{"mazes", std::move(mazes)}}};
}

Response Api::getMaze(std::string_view name) const {
    return guarded([&] {
        if (!isValidMazeName(name)) badRequest("Invalid maze name");
        const fs::path path = fs::path(config_.mazesDir) / (std::string(name) + ".txt");
        std::error_code ec;
        if (!fs::is_regular_file(path, ec)) fail(404, "Maze '" + std::string(name) + "' not found");

        std::string error;
        const auto grid = Grid::loadFile(path.string(), &error);
        if (!grid) fail(500, "Maze '" + std::string(name) + "' is invalid: " + error);
        if (!fitsApiLimits(*grid)) fail(500, "Maze '" + std::string(name) + "' exceeds the API size limit");

        Json json = gridToJson(*grid);
        json["name"] = std::string(name);
        return Response{200, std::move(json)};
    });
}

Response Api::generateMaze(std::string_view body) const {
    return guarded([&] {
        const Json request = parseBody(body);
        const int width = readDimension(request, "width", kMinGeneratedDimension, kMaxApiDimension);
        const int height = readDimension(request, "height", kMinGeneratedDimension, kMaxApiDimension);

        std::uint32_t seed = 0;
        if (const auto it = request.find("seed"); it != request.end() && !it->is_null()) {
            seed = static_cast<std::uint32_t>(
                readInt(*it, "seed", 0, std::numeric_limits<std::uint32_t>::max()));
        } else {
            seed = std::random_device{}();
        }

        double loops = kDefaultLoops;
        if (const auto it = request.find("loops"); it != request.end() && !it->is_null()) {
            if (!it->is_number()) badRequest("'loops' must be a number");
            loops = it->get<double>();
            if (!(loops >= 0.0 && loops <= 1.0)) badRequest("'loops' must be between 0 and 1");
        }

        Json json = gridToJson(pathcore::generateMaze(width, height, seed, loops));
        json["seed"] = seed;
        json["loops"] = loops;
        return Response{200, std::move(json)};
    });
}

Json gridToJson(const Grid& grid) {
    std::vector<Point> walls;
    for (std::size_t i = 0; i < grid.cellCount(); ++i) {
        const Point p = grid.point(i);
        if (grid.isWall(p)) walls.push_back(p);
    }
    Json json{{"width", grid.width()}, {"height", grid.height()}, {"walls", pointsToJson(walls)}};
    json["start"] = grid.start() ? pointToJson(*grid.start()) : Json(nullptr);
    json["end"] = grid.end() ? pointToJson(*grid.end()) : Json(nullptr);
    return json;
}

Json resultToJson(Algorithm algorithm, const pathcore::SearchResult& result) {
    return Json{{"algorithm", pathcore::toId(algorithm)},
                {"found", result.found},
                {"visited", pointsToJson(result.visited)},
                {"path", pointsToJson(result.path)},
                {"stats",
                 {{"visitedCount", result.stats.visitedCount},
                  {"pathLength", result.stats.pathLength},
                  {"elapsedMs", result.stats.elapsedMs}}}};
}

bool isValidMazeName(std::string_view name) noexcept {
    if (name.empty() || name.size() > 64) return false;
    return std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

}  // namespace pathd
