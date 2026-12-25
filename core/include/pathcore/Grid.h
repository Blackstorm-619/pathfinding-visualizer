#ifndef PATHCORE_GRID_H
#define PATHCORE_GRID_H

/// @file Grid.h
/// @brief Rendering-agnostic 2D grid model: walls, start and end markers, and
///        the plain-text maze file format.

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace pathcore {

/// @brief Integer cell coordinate. `x` grows right, `y` grows down.
struct Point {
    int x = 0;
    int y = 0;

    friend constexpr bool operator==(Point a, Point b) noexcept { return a.x == b.x && a.y == b.y; }
    friend constexpr bool operator!=(Point a, Point b) noexcept { return !(a == b); }
};

/// @brief What occupies a cell. Numeric values match the maze file format.
enum class CellType : std::uint8_t {
    Empty = 0,
    Wall  = 1,
    Start = 2,
    End   = 3,
};

/// @brief A width x height grid of cells with optional start and end markers.
///
/// The grid stores only the terrain (walls) and the two markers. Search state
/// (costs, parents, visited order) lives in the search algorithms' results, so a
/// `const Grid&` can be searched any number of times, concurrently if needed.
/// Cells are stored row-major in a flat vector; see index() and point().
class Grid {
public:
    /// @brief Largest accepted width or height, for both construction and loading.
    ///        Bounds memory use when parsing untrusted maze files.
    static constexpr int kMaxDimension = 1000;

    /// @brief Create an empty grid with no walls and no start/end markers.
    /// @throws std::invalid_argument unless 1 <= width, height <= kMaxDimension.
    Grid(int width, int height);

    /// @name Dimensions and indexing
    /// @{
    [[nodiscard]] int width() const noexcept { return width_; }
    [[nodiscard]] int height() const noexcept { return height_; }
    /// @brief Total number of cells (`width * height`).
    [[nodiscard]] std::size_t cellCount() const noexcept { return walls_.size(); }
    /// @brief True if `p` lies inside the grid.
    [[nodiscard]] bool inBounds(Point p) const noexcept;
    /// @brief Row-major flat index of `p`. Precondition: inBounds(p).
    [[nodiscard]] std::size_t index(Point p) const noexcept;
    /// @brief Inverse of index(). Precondition: `i < cellCount()`.
    [[nodiscard]] Point point(std::size_t i) const noexcept;
    /// @}

    /// @name Cell queries
    /// @{
    /// @brief True if `p` is in bounds and holds a wall.
    [[nodiscard]] bool isWall(Point p) const noexcept;
    /// @brief True if `p` is in bounds and is not a wall.
    [[nodiscard]] bool isWalkable(Point p) const noexcept;
    /// @brief Effective type of `p` (start/end take precedence over terrain).
    /// @throws std::out_of_range if `p` is out of bounds.
    [[nodiscard]] CellType cellType(Point p) const;
    /// @brief Walkable 4-connected neighbours of `p`, in the order up, down, left, right.
    [[nodiscard]] std::vector<Point> neighbors(Point p) const;
    /// @}

    /// @name Editing
    /// @{
    /// @brief Toggle the wall at `p`. Out-of-bounds points and the start/end cells
    ///        are ignored. @return true if the cell changed.
    bool toggleWall(Point p) noexcept;
    /// @brief Set or clear the wall at `p`. Ignored for out-of-bounds points and the
    ///        start/end cells. @return true if the cell changed.
    bool setWall(Point p, bool wall) noexcept;
    /// @brief Move the start marker to `p`, clearing any wall there.
    /// @return false (and no change) if `p` is out of bounds or is the end cell.
    bool setStart(Point p) noexcept;
    /// @brief Move the end marker to `p`, clearing any wall there.
    /// @return false (and no change) if `p` is out of bounds or is the start cell.
    bool setEnd(Point p) noexcept;
    /// @brief Remove all walls and both markers.
    void reset() noexcept;
    /// @}

    [[nodiscard]] std::optional<Point> start() const noexcept { return start_; }
    [[nodiscard]] std::optional<Point> end() const noexcept { return end_; }

    /// @name Maze file format
    /// Plain text: `width height` (each 1..kMaxDimension), then exactly
    /// `width * height` whitespace-separated integers in row-major order:
    /// 0 empty, 1 wall, 2 start, 3 end. The legacy values 4 (path) and 5
    /// (visited) written by older versions are accepted and load as empty.
    /// At most one start and one end are allowed; either may be absent.
    /// @{
    /// @brief Parse a maze.
    /// @param error If non-null, receives a human-readable reason on failure.
    /// @return The grid, or std::nullopt if the input is invalid.
    [[nodiscard]] static std::optional<Grid> load(std::istream& in, std::string* error = nullptr);
    /// @brief Open `path` and parse it with load(std::istream&, std::string*).
    [[nodiscard]] static std::optional<Grid> loadFile(const std::string& path, std::string* error = nullptr);
    /// @brief Write the grid (walls and markers only). @return false on I/O error.
    bool save(std::ostream& out) const;
    /// @brief Convenience wrapper around save(std::ostream&).
    bool saveFile(const std::string& path) const;
    /// @}

private:
    int width_;
    int height_;
    std::vector<std::uint8_t> walls_;  ///< 1 = wall, 0 = open; row-major.
    std::optional<Point> start_;
    std::optional<Point> end_;
};

}  // namespace pathcore

#endif  // PATHCORE_GRID_H
