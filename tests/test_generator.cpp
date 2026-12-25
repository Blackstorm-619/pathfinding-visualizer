#include "TestHelpers.h"

#include "pathcore/MazeGenerator.h"

#include <queue>
#include <stdexcept>
#include <vector>

using pathcore::Grid;
using pathcore::Point;

namespace {

/// Number of open cells reachable from `from` (flood fill, independent of pathcore::Search).
std::size_t reachableFrom(const Grid& grid, Point from) {
    std::vector<std::uint8_t> seen(grid.cellCount(), 0);
    std::queue<Point> queue;
    queue.push(from);
    seen[grid.index(from)] = 1;
    std::size_t count = 0;
    while (!queue.empty()) {
        const Point p = queue.front();
        queue.pop();
        ++count;
        for (const Point n : grid.neighbors(p)) {
            if (seen[grid.index(n)] == 0) {
                seen[grid.index(n)] = 1;
                queue.push(n);
            }
        }
    }
    return count;
}

std::size_t openCells(const Grid& grid) {
    std::size_t count = 0;
    for (std::size_t i = 0; i < grid.cellCount(); ++i) {
        if (grid.isWalkable(grid.point(i))) ++count;
    }
    return count;
}

/// Edges between adjacent open cells (each counted once).
std::size_t openEdges(const Grid& grid) {
    std::size_t edges = 0;
    for (std::size_t i = 0; i < grid.cellCount(); ++i) {
        const Point p = grid.point(i);
        if (!grid.isWalkable(p)) continue;
        if (grid.isWalkable(Point{p.x + 1, p.y})) ++edges;
        if (grid.isWalkable(Point{p.x, p.y + 1})) ++edges;
    }
    return edges;
}

}  // namespace

TEST_CASE("generated mazes are fully connected with reachable markers") {
    for (const auto& [w, h] : {std::pair{3, 3}, {4, 4}, {21, 15}, {40, 30}, {101, 81}, {200, 200}}) {
        for (std::uint32_t seed : {1u, 42u, 123456789u}) {
            INFO(w << "x" << h << " seed " << seed);
            const Grid maze = pathcore::generateMaze(w, h, seed, 0.0);
            CHECK(maze.width() == w);
            CHECK(maze.height() == h);
            REQUIRE(maze.start());
            REQUIRE(maze.end());
            CHECK(*maze.start() == Point{0, 0});
            CHECK(*maze.end() == Point{(w - 1) / 2 * 2, (h - 1) / 2 * 2});

            // Every open cell is reachable from the start: no sealed-off pockets.
            CHECK(reachableFrom(maze, *maze.start()) == openCells(maze));

            const auto result = pathcore::bfs(maze);
            CHECK(result.found);
            testutil::checkResultInvariants(maze, result);
        }
    }
}

TEST_CASE("loops=0 gives a perfect maze and loops>0 adds alternative routes") {
    const Grid perfect = pathcore::generateMaze(41, 31, 7, 0.0);
    // A connected graph is a tree (exactly one route between cells) iff edges == nodes - 1.
    CHECK(openEdges(perfect) == openCells(perfect) - 1);

    const Grid braided = pathcore::generateMaze(41, 31, 7, 0.3);
    CHECK(openEdges(braided) > openCells(braided) - 1);
    CHECK(reachableFrom(braided, *braided.start()) == openCells(braided));

    // With loops, DFS should usually wander off the shortest route.
    const auto bfs = pathcore::bfs(braided);
    const auto dfs = pathcore::dfs(braided);
    CHECK(dfs.found);
    CHECK(dfs.stats.pathLength >= bfs.stats.pathLength);
}

TEST_CASE("generation is deterministic per seed") {
    const Grid a = pathcore::generateMaze(31, 21, 2026, 0.1);
    const Grid b = pathcore::generateMaze(31, 21, 2026, 0.1);
    const Grid c = pathcore::generateMaze(31, 21, 2027, 0.1);
    CHECK(testutil::toText(a) == testutil::toText(b));
    CHECK(testutil::toText(a) != testutil::toText(c));
}

TEST_CASE("generation pins the exact output for a known seed") {
    // Guards cross-platform determinism (seeds shared between users must give the
    // same maze on every compiler) and catches accidental algorithm changes.
    const Grid maze = pathcore::generateMaze(7, 5, 1, 0.0);
    CHECK(testutil::toText(maze) ==
          "7 5\n"
          "2 0 0 0 0 1 0 \n"
          "1 1 1 1 0 1 0 \n"
          "0 0 0 1 0 0 0 \n"
          "0 1 1 1 1 1 0 \n"
          "0 0 0 0 0 0 3 \n");
    const auto bfs = pathcore::bfs(maze);
    CHECK(bfs.found);
    CHECK(bfs.stats.pathLength == 10);
    CHECK(openEdges(maze) == openCells(maze) - 1);
}

TEST_CASE("generator validates its arguments") {
    CHECK_THROWS_AS(static_cast<void>(pathcore::generateMaze(2, 10, 1)), std::invalid_argument);
    CHECK_THROWS_AS(static_cast<void>(pathcore::generateMaze(10, 2, 1)), std::invalid_argument);
    CHECK_THROWS_AS(static_cast<void>(pathcore::generateMaze(Grid::kMaxDimension + 1, 10, 1)),
                    std::invalid_argument);
    // loops outside [0, 1] is clamped, not an error.
    CHECK_NOTHROW(static_cast<void>(pathcore::generateMaze(11, 11, 1, -5.0)));
    CHECK_NOTHROW(static_cast<void>(pathcore::generateMaze(11, 11, 1, 5.0)));
}
