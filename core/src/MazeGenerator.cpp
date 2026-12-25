#include "pathcore/MazeGenerator.h"

#include <algorithm>
#include <cstddef>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace pathcore {
namespace {

/// Portable helpers on top of std::mt19937 (whose output sequence is fully
/// specified), avoiding std::uniform_*_distribution, whose results differ
/// between standard-library implementations.
class Random {
public:
    explicit Random(std::uint32_t seed) : engine_(seed) {}

    /// Uniform-ish integer in [0, n). The modulo bias is negligible for n << 2^32.
    std::size_t below(std::size_t n) { return static_cast<std::size_t>(engine_()) % n; }

    /// True with probability p (p in [0, 1]).
    bool chance(double p) {
        return static_cast<double>(engine_()) < p * 4294967296.0;  // 2^32
    }

private:
    std::mt19937 engine_;
};

}  // namespace

Grid generateMaze(int width, int height, std::uint32_t seed, double loops) {
    if (width < kMinMazeDimension || height < kMinMazeDimension || width > Grid::kMaxDimension ||
        height > Grid::kMaxDimension) {
        throw std::invalid_argument("Maze dimensions must be between " + std::to_string(kMinMazeDimension) +
                                    " and " + std::to_string(Grid::kMaxDimension));
    }
    loops = std::clamp(loops, 0.0, 1.0);

    Grid grid(width, height);
    for (std::size_t i = 0; i < grid.cellCount(); ++i) {
        grid.setWall(grid.point(i), true);
    }

    Random rng(seed);

    // 1. Carve a spanning tree over the even-coordinate cells.
    const Point origin{0, 0};
    grid.setWall(origin, false);
    std::vector<Point> stack{origin};
    while (!stack.empty()) {
        const Point current = stack.back();

        Point options[4];
        std::size_t count = 0;
        static constexpr int kDx[] = {0, 0, -2, 2};
        static constexpr int kDy[] = {-2, 2, 0, 0};
        for (int d = 0; d < 4; ++d) {
            const Point next{current.x + kDx[d], current.y + kDy[d]};
            if (grid.isWall(next)) options[count++] = next;  // in bounds and not yet carved
        }

        if (count == 0) {
            stack.pop_back();
            continue;
        }
        const Point next = options[rng.below(count)];
        grid.setWall(Point{(current.x + next.x) / 2, (current.y + next.y) / 2}, false);
        grid.setWall(next, false);
        stack.push_back(next);
    }

    // 2. On even-sized grids the last column/row lies between no two cells and
    //    would stay solid; open some dead-end stubs into it so the edge looks natural.
    if (width % 2 == 0) {
        for (int y = 0; y < height; y += 2) {
            if (rng.chance(0.5)) grid.setWall(Point{width - 1, y}, false);
        }
    }
    if (height % 2 == 0) {
        for (int x = 0; x < width; x += 2) {
            if (rng.chance(0.5)) grid.setWall(Point{x, height - 1}, false);
        }
    }

    // 3. Optionally knock out internal walls that separate two passages, creating loops.
    if (loops > 0.0) {
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const Point p{x, y};
                if (!grid.isWall(p) || (x % 2 == 0) == (y % 2 == 0)) continue;  // only walls between cells
                const bool horizontal = grid.isWalkable(Point{x - 1, y}) && grid.isWalkable(Point{x + 1, y});
                const bool vertical = grid.isWalkable(Point{x, y - 1}) && grid.isWalkable(Point{x, y + 1});
                if ((horizontal || vertical) && rng.chance(loops)) {
                    grid.setWall(p, false);
                }
            }
        }
    }

    // 4. Markers: top-left and the bottom-right-most carved cell.
    const Point end{(width - 1) / 2 * 2, (height - 1) / 2 * 2};
    grid.setStart(origin);
    grid.setEnd(end);
    return grid;
}

}  // namespace pathcore
