#include "pathcore/Search.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <queue>
#include <utility>

namespace pathcore {
namespace {

using Clock = std::chrono::steady_clock;

constexpr std::size_t kNoParent = std::numeric_limits<std::size_t>::max();
constexpr int kUnreached = std::numeric_limits<int>::max();

/// Walk parent links back from `endIdx` and return the start-to-end path.
std::vector<Point> buildPath(const Grid& grid, const std::vector<std::size_t>& parent,
                             std::size_t endIdx) {
    std::vector<Point> path;
    for (std::size_t i = endIdx; i != kNoParent; i = parent[i]) {
        path.push_back(grid.point(i));
    }
    std::reverse(path.begin(), path.end());
    return path;
}

/// Fill in the derived statistics once a search has finished.
void finalize(SearchResult& result, Clock::time_point startedAt) {
    result.stats.visitedCount = result.visited.size();
    result.stats.pathLength = result.path.empty() ? 0 : result.path.size() - 1;
    result.stats.elapsedMs =
        std::chrono::duration<double, std::milli>(Clock::now() - startedAt).count();
}

/// Best-first search shared by Dijkstra (heuristic == 0) and A*.
///
/// Open-set ties are broken by lower heuristic, then by insertion order, which
/// keeps results deterministic and makes A* hug the goal direction.
template <typename Heuristic>
SearchResult bestFirst(const Grid& grid, Heuristic heuristic) {
    const auto startedAt = Clock::now();
    SearchResult result;
    if (!grid.start() || !grid.end()) {
        finalize(result, startedAt);
        return result;
    }

    const Point start = *grid.start();
    const Point goal = *grid.end();
    const std::size_t goalIdx = grid.index(goal);
    const std::size_t n = grid.cellCount();

    std::vector<int> cost(n, kUnreached);
    std::vector<std::size_t> parent(n, kNoParent);
    std::vector<std::uint8_t> closed(n, 0);

    struct Node {
        int f;
        int h;
        std::uint64_t seq;
        std::size_t idx;
    };
    const auto worse = [](const Node& a, const Node& b) {
        if (a.f != b.f) return a.f > b.f;
        if (a.h != b.h) return a.h > b.h;
        return a.seq > b.seq;
    };
    std::priority_queue<Node, std::vector<Node>, decltype(worse)> open(worse);
    std::uint64_t seq = 0;

    const std::size_t startIdx = grid.index(start);
    const int startH = heuristic(start, goal);
    cost[startIdx] = 0;
    open.push(Node{startH, startH, seq++, startIdx});

    while (!open.empty()) {
        const Node current = open.top();
        open.pop();
        if (closed[current.idx] != 0) continue;  // stale queue entry
        closed[current.idx] = 1;

        const Point p = grid.point(current.idx);
        result.visited.push_back(p);

        if (current.idx == goalIdx) {
            result.found = true;
            result.path = buildPath(grid, parent, goalIdx);
            break;
        }

        for (const Point next : grid.neighbors(p)) {
            const std::size_t nextIdx = grid.index(next);
            if (closed[nextIdx] != 0) continue;
            const int newCost = cost[current.idx] + 1;
            if (newCost < cost[nextIdx]) {
                cost[nextIdx] = newCost;
                parent[nextIdx] = current.idx;
                const int h = heuristic(next, goal);
                open.push(Node{newCost + h, h, seq++, nextIdx});
            }
        }
    }

    finalize(result, startedAt);
    return result;
}

}  // namespace

int manhattan(Point a, Point b) noexcept {
    return std::abs(a.x - b.x) + std::abs(a.y - b.y);
}

SearchResult dijkstra(const Grid& grid) {
    return bestFirst(grid, [](Point, Point) { return 0; });
}

SearchResult aStar(const Grid& grid) {
    return bestFirst(grid, manhattan);
}

SearchResult bfs(const Grid& grid) {
    const auto startedAt = Clock::now();
    SearchResult result;
    if (!grid.start() || !grid.end()) {
        finalize(result, startedAt);
        return result;
    }

    const std::size_t goalIdx = grid.index(*grid.end());
    const std::size_t n = grid.cellCount();
    std::vector<std::size_t> parent(n, kNoParent);
    std::vector<std::uint8_t> seen(n, 0);
    std::queue<std::size_t> queue;

    const std::size_t startIdx = grid.index(*grid.start());
    seen[startIdx] = 1;
    queue.push(startIdx);

    while (!queue.empty()) {
        const std::size_t currentIdx = queue.front();
        queue.pop();
        const Point p = grid.point(currentIdx);
        result.visited.push_back(p);

        if (currentIdx == goalIdx) {
            result.found = true;
            result.path = buildPath(grid, parent, goalIdx);
            break;
        }

        for (const Point next : grid.neighbors(p)) {
            const std::size_t nextIdx = grid.index(next);
            if (seen[nextIdx] == 0) {
                seen[nextIdx] = 1;
                parent[nextIdx] = currentIdx;
                queue.push(nextIdx);
            }
        }
    }

    finalize(result, startedAt);
    return result;
}

SearchResult dfs(const Grid& grid) {
    const auto startedAt = Clock::now();
    SearchResult result;
    if (!grid.start() || !grid.end()) {
        finalize(result, startedAt);
        return result;
    }

    const std::size_t goalIdx = grid.index(*grid.end());
    const std::size_t n = grid.cellCount();
    std::vector<std::size_t> parent(n, kNoParent);
    std::vector<std::uint8_t> visited(n, 0);

    // Each stack entry remembers who pushed it, so the parent recorded when a
    // cell is first popped is its true predecessor in the DFS tree.
    std::vector<std::pair<std::size_t, std::size_t>> stack;  // (cell, pushedBy)
    stack.emplace_back(grid.index(*grid.start()), kNoParent);

    while (!stack.empty()) {
        const auto [currentIdx, pushedBy] = stack.back();
        stack.pop_back();
        if (visited[currentIdx] != 0) continue;
        visited[currentIdx] = 1;
        parent[currentIdx] = pushedBy;

        const Point p = grid.point(currentIdx);
        result.visited.push_back(p);

        if (currentIdx == goalIdx) {
            result.found = true;
            result.path = buildPath(grid, parent, goalIdx);
            break;
        }

        for (const Point next : grid.neighbors(p)) {
            const std::size_t nextIdx = grid.index(next);
            if (visited[nextIdx] == 0) {
                stack.emplace_back(nextIdx, currentIdx);
            }
        }
    }

    finalize(result, startedAt);
    return result;
}

SearchResult solve(const Grid& grid, Algorithm algorithm) {
    switch (algorithm) {
        case Algorithm::Dijkstra: return dijkstra(grid);
        case Algorithm::AStar:    return aStar(grid);
        case Algorithm::BFS:      return bfs(grid);
        case Algorithm::DFS:      return dfs(grid);
    }
    return SearchResult{};
}

std::string_view toId(Algorithm algorithm) noexcept {
    switch (algorithm) {
        case Algorithm::Dijkstra: return "dijkstra";
        case Algorithm::AStar:    return "astar";
        case Algorithm::BFS:      return "bfs";
        case Algorithm::DFS:      return "dfs";
    }
    return "unknown";
}

std::string_view displayName(Algorithm algorithm) noexcept {
    switch (algorithm) {
        case Algorithm::Dijkstra: return "Dijkstra";
        case Algorithm::AStar:    return "A*";
        case Algorithm::BFS:      return "BFS";
        case Algorithm::DFS:      return "DFS";
    }
    return "Unknown";
}

std::optional<Algorithm> parseAlgorithm(std::string_view id) noexcept {
    for (const Algorithm a : kAllAlgorithms) {
        if (toId(a) == id) return a;
    }
    return std::nullopt;
}

}  // namespace pathcore
