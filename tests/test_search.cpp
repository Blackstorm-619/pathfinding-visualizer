#include "TestHelpers.h"

#include <random>
#include <string>

using pathcore::Algorithm;
using pathcore::Grid;
using pathcore::Point;
using pathcore::SearchResult;
using testutil::checkResultInvariants;
using testutil::gridFrom;

namespace {

constexpr Algorithm kShortestPathAlgorithms[] = {Algorithm::Dijkstra, Algorithm::AStar, Algorithm::BFS};

std::string nameOf(Algorithm a) { return std::string(pathcore::displayName(a)); }

}  // namespace

TEST_CASE("shortest-path algorithms agree on hand-built mazes") {
    struct Case {
        const char* name;
        Grid grid;
        std::size_t expectedLength;
    };
    const Case cases[] = {
        {"adjacent", gridFrom({"SE"}), 1},
        {"corridor", gridFrom({"S....E"}), 5},
        {"open square", gridFrom({"S...", "....", "....", "...E"}), 6},
        {"detour around walls", gridFrom({"S.#....",
                                          "..#.##.",
                                          "..#.#E.",
                                          "....#.."}), 15},
    };

    for (const Case& c : cases) {
        for (const Algorithm a : kShortestPathAlgorithms) {
            INFO(c.name << " / " << nameOf(a));
            const SearchResult r = pathcore::solve(c.grid, a);
            CHECK(r.found);
            CHECK(r.stats.pathLength == c.expectedLength);
            checkResultInvariants(c.grid, r);
        }
        INFO(c.name << " / DFS");
        const SearchResult r = pathcore::dfs(c.grid);
        CHECK(r.found);
        CHECK(r.stats.pathLength >= c.expectedLength);
        checkResultInvariants(c.grid, r);
    }
}

TEST_CASE("randomized grids: BFS, Dijkstra and A* agree and every path is valid") {
    std::mt19937 rng(20261225);  // fixed seed: deterministic test
    std::uniform_int_distribution<int> size(2, 40);
    std::uniform_real_distribution<double> density(0.0, 0.45);

    int solvable = 0;
    int unsolvable = 0;
    for (int trial = 0; trial < 250; ++trial) {
        const Grid grid = testutil::randomGrid(rng, size(rng), size(rng), density(rng));
        INFO("trial " << trial << " (" << grid.width() << "x" << grid.height() << ")");

        const SearchResult bfs = pathcore::bfs(grid);
        const SearchResult dijkstra = pathcore::dijkstra(grid);
        const SearchResult astar = pathcore::aStar(grid);
        const SearchResult dfs = pathcore::dfs(grid);

        for (const SearchResult* r : {&bfs, &dijkstra, &astar, &dfs}) {
            checkResultInvariants(grid, *r);
        }

        CHECK(dijkstra.found == bfs.found);
        CHECK(astar.found == bfs.found);
        CHECK(dfs.found == bfs.found);
        CHECK(dijkstra.stats.pathLength == bfs.stats.pathLength);
        CHECK(astar.stats.pathLength == bfs.stats.pathLength);
        CHECK(dfs.stats.pathLength >= bfs.stats.pathLength);

        // A* never expands more cells than Dijkstra on these unit-cost grids.
        if (bfs.found) CHECK(astar.stats.visitedCount <= dijkstra.stats.visitedCount);

        (bfs.found ? solvable : unsolvable) += 1;
    }
    // Make sure the generator really exercised both outcomes.
    CHECK(solvable > 50);
    CHECK(unsolvable > 10);
}

TEST_CASE("found=false when no path exists, after exploring the whole reachable region") {
    SUBCASE("wall splits the grid") {
        const Grid grid = gridFrom({"S.#..",
                                    "..#.E",
                                    "..#.."});
        for (const Algorithm a : pathcore::kAllAlgorithms) {
            INFO(nameOf(a));
            const SearchResult r = pathcore::solve(grid, a);
            CHECK_FALSE(r.found);
            CHECK(r.path.empty());
            CHECK(r.stats.pathLength == 0);
            CHECK(r.stats.visitedCount == 6);  // the 2x3 region left of the wall
            checkResultInvariants(grid, r);
        }
    }
    SUBCASE("end boxed in by walls") {
        const Grid grid = gridFrom({"S....",
                                    "...#.",
                                    "..#E#",
                                    "...#."});
        for (const Algorithm a : pathcore::kAllAlgorithms) {
            INFO(nameOf(a));
            const SearchResult r = pathcore::solve(grid, a);
            CHECK_FALSE(r.found);
            // 20 cells - 4 walls - the end - the isolated corner (4,3).
            CHECK(r.stats.visitedCount == 14);
            checkResultInvariants(grid, r);
        }
    }
}

TEST_CASE("missing start or end yields an empty result") {
    Grid noMarkers(5, 5);
    Grid onlyStart(5, 5);
    onlyStart.setStart(Point{0, 0});
    Grid onlyEnd(5, 5);
    onlyEnd.setEnd(Point{4, 4});

    for (const Grid* grid : {&noMarkers, &onlyStart, &onlyEnd}) {
        for (const Algorithm a : pathcore::kAllAlgorithms) {
            INFO(nameOf(a));
            const SearchResult r = pathcore::solve(*grid, a);
            CHECK_FALSE(r.found);
            CHECK(r.visited.empty());
            CHECK(r.path.empty());
            CHECK(r.stats.visitedCount == 0);
        }
    }
}

TEST_CASE("DFS returns the route it explored, not a shortest path") {
    // On an open grid DFS snakes far from the straight line BFS takes.
    const Grid grid = gridFrom({"S.........",
                                "..........",
                                "..........",
                                "..........",
                                ".........E"});
    const SearchResult dfs = pathcore::dfs(grid);
    const SearchResult bfs = pathcore::bfs(grid);
    checkResultInvariants(grid, dfs);
    REQUIRE(dfs.found);
    CHECK(bfs.stats.pathLength == 13);
    CHECK(dfs.stats.pathLength > bfs.stats.pathLength);
}

TEST_CASE("A* expands only the optimal corridor on an open grid") {
    // With the Manhattan heuristic and lower-h tie-breaking, A* walks straight
    // to the goal: it expands exactly the cells on its path.
    const Grid grid = gridFrom({"S.........",
                                "..........",
                                "..........",
                                "..........",
                                "..........",
                                "..........",
                                "..........",
                                "..........",
                                "..........",
                                ".........E"});
    const SearchResult r = pathcore::aStar(grid);
    checkResultInvariants(grid, r);
    CHECK(r.stats.pathLength == 18);
    CHECK(r.stats.visitedCount == r.path.size());
}

TEST_CASE("searches are deterministic") {
    std::mt19937 rng(7);
    const Grid grid = testutil::randomGrid(rng, 30, 30, 0.25);
    for (const Algorithm a : pathcore::kAllAlgorithms) {
        INFO(nameOf(a));
        const SearchResult first = pathcore::solve(grid, a);
        const SearchResult second = pathcore::solve(grid, a);
        CHECK(first.found == second.found);
        CHECK(first.visited == second.visited);
        CHECK(first.path == second.path);
    }
}

TEST_CASE("largest allowed grid is searchable") {
    Grid grid(Grid::kMaxDimension, Grid::kMaxDimension);
    grid.setStart(Point{0, 0});
    grid.setEnd(Point{Grid::kMaxDimension - 1, Grid::kMaxDimension - 1});
    const SearchResult r = pathcore::bfs(grid);
    CHECK(r.found);
    CHECK(r.stats.pathLength == 2 * (Grid::kMaxDimension - 1));
    CHECK(r.stats.visitedCount == grid.cellCount());
}

TEST_CASE("manhattan distance") {
    CHECK(pathcore::manhattan(Point{0, 0}, Point{0, 0}) == 0);
    CHECK(pathcore::manhattan(Point{1, 2}, Point{4, 6}) == 7);
    CHECK(pathcore::manhattan(Point{4, 6}, Point{1, 2}) == 7);
    CHECK(pathcore::manhattan(Point{-3, 0}, Point{3, 0}) == 6);
}

TEST_CASE("algorithm identifiers round-trip") {
    for (const Algorithm a : pathcore::kAllAlgorithms) {
        INFO(nameOf(a));
        const auto parsed = pathcore::parseAlgorithm(pathcore::toId(a));
        REQUIRE(parsed);
        CHECK(*parsed == a);
        CHECK_FALSE(pathcore::displayName(a).empty());
    }
    CHECK(pathcore::toId(Algorithm::AStar) == "astar");
    CHECK(pathcore::displayName(Algorithm::AStar) == "A*");
    CHECK_FALSE(pathcore::parseAlgorithm("").has_value());
    CHECK_FALSE(pathcore::parseAlgorithm("ASTAR").has_value());
    CHECK_FALSE(pathcore::parseAlgorithm("greedy").has_value());
}
