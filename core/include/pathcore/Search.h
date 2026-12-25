#ifndef PATHCORE_SEARCH_H
#define PATHCORE_SEARCH_H

/// @file Search.h
/// @brief Pathfinding algorithms over a pathcore::Grid. All functions are pure:
///        they never modify the grid and return everything needed to animate
///        or report the search.

#include "pathcore/Grid.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace pathcore {

/// @brief The available search algorithms.
enum class Algorithm {
    Dijkstra,
    AStar,
    BFS,
    DFS,
};

/// @brief All algorithms, in display order.
inline constexpr std::array<Algorithm, 4> kAllAlgorithms{
    Algorithm::Dijkstra, Algorithm::AStar, Algorithm::BFS, Algorithm::DFS};

/// @brief Summary numbers for one search run.
struct SearchStats {
    std::size_t visitedCount = 0;  ///< Cells expanded (== visited.size()).
    std::size_t pathLength = 0;    ///< Moves from start to end (path.size() - 1); 0 if not found.
    double elapsedMs = 0.0;        ///< Wall-clock time spent in the search.
};

/// @brief Outcome of a search.
struct SearchResult {
    bool found = false;           ///< True if a path from start to end exists and was found.
    std::vector<Point> visited;   ///< Cells in the order they were expanded (includes start, and end if found).
    std::vector<Point> path;      ///< Start-to-end path, both inclusive; empty if not found.
    SearchStats stats;
};

/// @brief Run `algorithm` on `grid`. Returns `found == false` with empty
///        vectors if the grid has no start or end marker.
[[nodiscard]] SearchResult solve(const Grid& grid, Algorithm algorithm);

/// @brief Dijkstra's algorithm (uniform edge cost 1). Finds a shortest path.
[[nodiscard]] SearchResult dijkstra(const Grid& grid);
/// @brief A* with the Manhattan-distance heuristic. Finds a shortest path.
[[nodiscard]] SearchResult aStar(const Grid& grid);
/// @brief Breadth-first search. Finds a shortest path on this unweighted grid.
[[nodiscard]] SearchResult bfs(const Grid& grid);
/// @brief Depth-first search. Finds *a* path, usually not the shortest.
[[nodiscard]] SearchResult dfs(const Grid& grid);

/// @brief Manhattan distance |dx| + |dy|; admissible and consistent on a 4-connected grid.
[[nodiscard]] int manhattan(Point a, Point b) noexcept;

/// @brief Stable lowercase identifier: "dijkstra", "astar", "bfs", "dfs".
[[nodiscard]] std::string_view toId(Algorithm algorithm) noexcept;
/// @brief Human-readable name, e.g. "A*".
[[nodiscard]] std::string_view displayName(Algorithm algorithm) noexcept;
/// @brief Inverse of toId(). @return std::nullopt for unknown identifiers.
[[nodiscard]] std::optional<Algorithm> parseAlgorithm(std::string_view id) noexcept;

}  // namespace pathcore

#endif  // PATHCORE_SEARCH_H
