#include "pathcore/Grid.h"

#include <algorithm>
#include <fstream>
#include <istream>
#include <ostream>
#include <sstream>
#include <stdexcept>

namespace pathcore {

namespace {

bool validDimension(int d) noexcept { return d >= 1 && d <= Grid::kMaxDimension; }

/// Store `message` in `*error` (if requested) and return std::nullopt.
std::nullopt_t fail(std::string* error, const std::string& message) {
    if (error) *error = message;
    return std::nullopt;
}

std::string describe(Point p) {
    std::ostringstream os;
    os << '(' << p.x << ", " << p.y << ')';
    return os.str();
}

}  // namespace

Grid::Grid(int width, int height) : width_(width), height_(height) {
    if (!validDimension(width) || !validDimension(height)) {
        throw std::invalid_argument("Grid dimensions must be between 1 and " +
                                    std::to_string(kMaxDimension));
    }
    walls_.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
}

bool Grid::inBounds(Point p) const noexcept {
    return p.x >= 0 && p.x < width_ && p.y >= 0 && p.y < height_;
}

std::size_t Grid::index(Point p) const noexcept {
    return static_cast<std::size_t>(p.y) * static_cast<std::size_t>(width_) +
           static_cast<std::size_t>(p.x);
}

Point Grid::point(std::size_t i) const noexcept {
    const auto w = static_cast<std::size_t>(width_);
    return Point{static_cast<int>(i % w), static_cast<int>(i / w)};
}

bool Grid::isWall(Point p) const noexcept {
    return inBounds(p) && walls_[index(p)] != 0;
}

bool Grid::isWalkable(Point p) const noexcept {
    return inBounds(p) && walls_[index(p)] == 0;
}

CellType Grid::cellType(Point p) const {
    if (!inBounds(p)) {
        throw std::out_of_range("Cell out of bounds");
    }
    if (start_ && *start_ == p) return CellType::Start;
    if (end_ && *end_ == p) return CellType::End;
    return walls_[index(p)] != 0 ? CellType::Wall : CellType::Empty;
}

std::vector<Point> Grid::neighbors(Point p) const {
    static constexpr int kDx[] = {0, 0, -1, 1};
    static constexpr int kDy[] = {-1, 1, 0, 0};

    std::vector<Point> result;
    result.reserve(4);
    for (int i = 0; i < 4; ++i) {
        const Point n{p.x + kDx[i], p.y + kDy[i]};
        if (isWalkable(n)) {
            result.push_back(n);
        }
    }
    return result;
}

bool Grid::toggleWall(Point p) noexcept {
    return inBounds(p) && setWall(p, walls_[index(p)] == 0);
}

bool Grid::setWall(Point p, bool wall) noexcept {
    if (!inBounds(p) || (start_ && *start_ == p) || (end_ && *end_ == p)) {
        return false;
    }
    const std::uint8_t value = wall ? 1 : 0;
    std::uint8_t& cell = walls_[index(p)];
    if (cell == value) return false;
    cell = value;
    return true;
}

bool Grid::setStart(Point p) noexcept {
    if (!inBounds(p) || (end_ && *end_ == p)) return false;
    walls_[index(p)] = 0;
    start_ = p;
    return true;
}

bool Grid::setEnd(Point p) noexcept {
    if (!inBounds(p) || (start_ && *start_ == p)) return false;
    walls_[index(p)] = 0;
    end_ = p;
    return true;
}

void Grid::reset() noexcept {
    std::fill(walls_.begin(), walls_.end(), std::uint8_t{0});
    start_.reset();
    end_.reset();
}

std::optional<Grid> Grid::load(std::istream& in, std::string* error) {
    int w = 0;
    int h = 0;
    if (!(in >> w >> h)) {
        return fail(error, "Missing or malformed header (expected 'width height')");
    }
    if (!validDimension(w) || !validDimension(h)) {
        return fail(error, "Invalid dimensions " + std::to_string(w) + "x" + std::to_string(h) +
                               " (each must be 1.." + std::to_string(kMaxDimension) + ")");
    }

    Grid grid(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const Point p{x, y};
            int value = 0;
            if (!(in >> value)) {
                if (in.eof()) {
                    return fail(error, "Unexpected end of file at cell " + describe(p) + "; expected " +
                                           std::to_string(w * h) + " cells for " + std::to_string(w) +
                                           "x" + std::to_string(h));
                }
                return fail(error, "Non-numeric value at cell " + describe(p));
            }
            switch (value) {
                case 0:  // Empty
                case 4:  // legacy Path
                case 5:  // legacy Visited
                    break;
                case 1:
                    grid.walls_[grid.index(p)] = 1;
                    break;
                case 2:
                    if (grid.start_) {
                        return fail(error, "Multiple start cells: " + describe(*grid.start_) + " and " + describe(p));
                    }
                    grid.start_ = p;
                    break;
                case 3:
                    if (grid.end_) {
                        return fail(error, "Multiple end cells: " + describe(*grid.end_) + " and " + describe(p));
                    }
                    grid.end_ = p;
                    break;
                default:
                    return fail(error, "Invalid cell value " + std::to_string(value) + " at " + describe(p) +
                                           " (allowed: 0-5)");
            }
        }
    }

    std::string extra;
    if (in >> extra) {
        return fail(error, "Unexpected data after " + std::to_string(w) + "x" + std::to_string(h) +
                               " cells (do the dimensions in the header match?)");
    }
    return grid;
}

std::optional<Grid> Grid::loadFile(const std::string& path, std::string* error) {
    std::ifstream file(path);
    if (!file) return fail(error, "Could not open file: " + path);
    return load(file, error);
}

bool Grid::save(std::ostream& out) const {
    out << width_ << ' ' << height_ << '\n';
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            out << static_cast<int>(cellType(Point{x, y})) << ' ';
        }
        out << '\n';
    }
    return static_cast<bool>(out);
}

bool Grid::saveFile(const std::string& path) const {
    std::ofstream file(path);
    if (!file) return false;
    return save(file) && static_cast<bool>(file.flush());
}

}  // namespace pathcore
