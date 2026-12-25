#ifndef PATHCORE_TEST_HELPERS_H
#define PATHCORE_TEST_HELPERS_H

/// @file TestHelpers.h
/// @brief Shared helpers for the pathcore unit tests.

#include "pathcore/Grid.h"
#include "pathcore/Search.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <utility>

namespace testutil {

/// Build a grid from ASCII rows: '#' wall, 'S' start, 'E' end, anything else empty.
inline pathcore::Grid gridFrom(std::initializer_list<const char*> rows) {
    const int height = static_cast<int>(rows.size());
    const int width = static_cast<int>(std::string(*rows.begin()).size());
    pathcore::Grid grid(width, height);
    int y = 0;
    for (const char* row : rows) {
        const std::string line(row);
        REQUIRE(static_cast<int>(line.size()) == width);
        for (int x = 0; x < width; ++x) {
            const pathcore::Point p{x, y};
            switch (line[static_cast<std::size_t>(x)]) {
                case '#': grid.setWall(p, true); break;
                case 'S': grid.setStart(p); break;
                case 'E': grid.setEnd(p); break;
                default: break;
            }
        }
        ++y;
    }
    return grid;
}

/// Random grid with the given wall density and distinct random start/end.
inline pathcore::Grid randomGrid(std::mt19937& rng, int width, int height, double wallDensity) {
    pathcore::Grid grid(width, height);
    std::bernoulli_distribution isWall(wallDensity);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (isWall(rng)) grid.setWall(pathcore::Point{x, y}, true);
        }
    }
    std::uniform_int_distribution<int> xs(0, width - 1);
    std::uniform_int_distribution<int> ys(0, height - 1);
    const pathcore::Point start{xs(rng), ys(rng)};
    pathcore::Point end{xs(rng), ys(rng)};
    while (end == start) end = pathcore::Point{xs(rng), ys(rng)};
    grid.setStart(start);
    grid.setEnd(end);
    return grid;
}

/// Serialize a grid to its maze-file text (handy for equality checks).
inline std::string toText(const pathcore::Grid& grid) {
    std::ostringstream out;
    REQUIRE(grid.save(out));
    return out.str();
}

/// Result of parsing maze text: the grid (if valid) and the error message.
struct ParseResult {
    std::optional<pathcore::Grid> grid;
    std::string error;
};

inline ParseResult parse(const std::string& text) {
    std::istringstream in(text);
    ParseResult result;
    result.grid = pathcore::Grid::load(in, &result.error);
    return result;
}

inline std::uint64_t key(pathcore::Point p) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.y)) << 32) |
           static_cast<std::uint32_t>(p.x);
}

/// Check every structural invariant of a SearchResult for `grid`.
inline void checkResultInvariants(const pathcore::Grid& grid, const pathcore::SearchResult& r) {
    CHECK(r.stats.visitedCount == r.visited.size());
    CHECK(r.stats.elapsedMs >= 0.0);

    // Visited cells are unique, walkable, and start with the start cell.
    std::set<std::uint64_t> seen;
    for (const pathcore::Point p : r.visited) {
        CHECK(grid.isWalkable(p));
        CHECK_MESSAGE(seen.insert(key(p)).second, "cell visited twice: (" << p.x << ", " << p.y << ")");
    }
    if (!r.visited.empty()) {
        REQUIRE(grid.start());
        CHECK(r.visited.front() == *grid.start());
    }

    if (!r.found) {
        CHECK(r.path.empty());
        CHECK(r.stats.pathLength == 0);
        return;
    }

    // Found: the path runs start -> end in unit steps over open, visited, distinct cells.
    REQUIRE(grid.start());
    REQUIRE(grid.end());
    REQUIRE_FALSE(r.path.empty());
    CHECK(r.path.front() == *grid.start());
    CHECK(r.path.back() == *grid.end());
    CHECK(r.visited.back() == *grid.end());
    CHECK(r.stats.pathLength == r.path.size() - 1);

    std::set<std::uint64_t> onPath;
    for (std::size_t i = 0; i < r.path.size(); ++i) {
        const pathcore::Point p = r.path[i];
        CHECK_MESSAGE(grid.isWalkable(p), "path crosses a wall at (" << p.x << ", " << p.y << ")");
        CHECK_MESSAGE(seen.count(key(p)) == 1, "path cell was never visited");
        CHECK_MESSAGE(onPath.insert(key(p)).second, "path revisits a cell");
        if (i > 0) {
            CHECK_MESSAGE(pathcore::manhattan(r.path[i - 1], p) == 1,
                          "path is not connected between step " << i - 1 << " and " << i);
        }
    }
}

}  // namespace testutil

#endif  // PATHCORE_TEST_HELPERS_H
