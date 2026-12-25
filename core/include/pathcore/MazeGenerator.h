#ifndef PATHCORE_MAZE_GENERATOR_H
#define PATHCORE_MAZE_GENERATOR_H

/// @file MazeGenerator.h
/// @brief Deterministic random maze generation (randomized depth-first search).

#include "pathcore/Grid.h"

#include <cstdint>

namespace pathcore {

/// @brief Smallest width/height generateMaze() accepts.
inline constexpr int kMinMazeDimension = 3;

/// @brief Generate a maze with a randomized depth-first search ("recursive backtracker").
///
/// Passages are carved between cells at even coordinates, so odd-sized grids
/// give the classic look. The start is placed at (0, 0) and the end at the
/// bottom-right-most passage cell; the end is always reachable.
///
/// With `loops == 0` the result is a perfect maze (exactly one route between any
/// two cells). Larger values remove that fraction of the remaining internal walls,
/// creating alternative routes so different algorithms find different paths.
///
/// The output depends only on the arguments: the same seed gives the same maze on
/// every platform (std::mt19937 with no standard-library distributions).
///
/// @param loops Fraction of removable internal walls to open, clamped to [0, 1].
/// @throws std::invalid_argument unless kMinMazeDimension <= width, height <= Grid::kMaxDimension.
[[nodiscard]] Grid generateMaze(int width, int height, std::uint32_t seed, double loops = 0.0);

}  // namespace pathcore

#endif  // PATHCORE_MAZE_GENERATOR_H
