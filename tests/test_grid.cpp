#include "TestHelpers.h"

#include <stdexcept>
#include <vector>

using pathcore::CellType;
using pathcore::Grid;
using pathcore::Point;

TEST_CASE("constructor validates dimensions") {
    CHECK_NOTHROW(Grid(1, 1));
    CHECK_NOTHROW(Grid(Grid::kMaxDimension, 1));
    CHECK_THROWS_AS(Grid(0, 5), std::invalid_argument);
    CHECK_THROWS_AS(Grid(5, 0), std::invalid_argument);
    CHECK_THROWS_AS(Grid(-1, 5), std::invalid_argument);
    CHECK_THROWS_AS(Grid(Grid::kMaxDimension + 1, 5), std::invalid_argument);

    const Grid grid(7, 3);
    CHECK(grid.width() == 7);
    CHECK(grid.height() == 3);
    CHECK(grid.cellCount() == 21);
    CHECK_FALSE(grid.start().has_value());
    CHECK_FALSE(grid.end().has_value());
}

TEST_CASE("index and point are inverse, row-major") {
    const Grid grid(7, 3);
    CHECK(grid.index(Point{0, 0}) == 0);
    CHECK(grid.index(Point{6, 0}) == 6);
    CHECK(grid.index(Point{0, 1}) == 7);
    CHECK(grid.index(Point{6, 2}) == 20);
    for (std::size_t i = 0; i < grid.cellCount(); ++i) {
        CHECK(grid.index(grid.point(i)) == i);
    }
}

TEST_CASE("bounds, walls and cell types") {
    Grid grid(4, 3);
    CHECK(grid.inBounds(Point{0, 0}));
    CHECK(grid.inBounds(Point{3, 2}));
    CHECK_FALSE(grid.inBounds(Point{4, 0}));
    CHECK_FALSE(grid.inBounds(Point{0, 3}));
    CHECK_FALSE(grid.inBounds(Point{-1, 0}));

    CHECK(grid.toggleWall(Point{1, 1}));
    CHECK(grid.isWall(Point{1, 1}));
    CHECK_FALSE(grid.isWalkable(Point{1, 1}));
    CHECK(grid.cellType(Point{1, 1}) == CellType::Wall);
    CHECK(grid.toggleWall(Point{1, 1}));
    CHECK(grid.cellType(Point{1, 1}) == CellType::Empty);

    CHECK(grid.setWall(Point{2, 2}, true));
    CHECK_FALSE(grid.setWall(Point{2, 2}, true));  // no change
    CHECK_FALSE(grid.toggleWall(Point{9, 9}));     // out of bounds
    CHECK_FALSE(grid.isWall(Point{9, 9}));
    CHECK_FALSE(grid.isWalkable(Point{9, 9}));
    CHECK_THROWS_AS(static_cast<void>(grid.cellType(Point{9, 9})), std::out_of_range);
}

TEST_CASE("start and end markers") {
    Grid grid(4, 3);
    grid.setWall(Point{0, 0}, true);

    SUBCASE("placing a marker clears the wall under it") {
        CHECK(grid.setStart(Point{0, 0}));
        CHECK(grid.cellType(Point{0, 0}) == CellType::Start);
        CHECK(grid.isWalkable(Point{0, 0}));
    }
    SUBCASE("moving a marker frees its old cell") {
        CHECK(grid.setStart(Point{1, 0}));
        CHECK(grid.setStart(Point{2, 0}));
        CHECK(grid.cellType(Point{1, 0}) == CellType::Empty);
        CHECK(*grid.start() == Point{2, 0});
    }
    SUBCASE("start and end can never share a cell") {
        CHECK(grid.setStart(Point{1, 1}));
        CHECK_FALSE(grid.setEnd(Point{1, 1}));
        CHECK(grid.setEnd(Point{2, 1}));
        CHECK_FALSE(grid.setStart(Point{2, 1}));
        CHECK(*grid.start() == Point{1, 1});
        CHECK(*grid.end() == Point{2, 1});
    }
    SUBCASE("markers cannot be walled over") {
        CHECK(grid.setStart(Point{1, 1}));
        CHECK(grid.setEnd(Point{2, 1}));
        CHECK_FALSE(grid.toggleWall(Point{1, 1}));
        CHECK_FALSE(grid.setWall(Point{2, 1}, true));
        CHECK(grid.cellType(Point{1, 1}) == CellType::Start);
        CHECK(grid.cellType(Point{2, 1}) == CellType::End);
    }
    SUBCASE("out-of-bounds markers are rejected") {
        CHECK_FALSE(grid.setStart(Point{4, 0}));
        CHECK_FALSE(grid.setEnd(Point{0, -1}));
        CHECK_FALSE(grid.start().has_value());
        CHECK_FALSE(grid.end().has_value());
    }
    SUBCASE("reset clears walls and markers") {
        grid.setStart(Point{1, 1});
        grid.setEnd(Point{2, 1});
        grid.reset();
        CHECK_FALSE(grid.start().has_value());
        CHECK_FALSE(grid.end().has_value());
        for (std::size_t i = 0; i < grid.cellCount(); ++i) {
            CHECK_FALSE(grid.isWall(grid.point(i)));
        }
    }
}

TEST_CASE("neighbors are walkable, in bounds, ordered up/down/left/right") {
    const Grid grid = testutil::gridFrom({"...",
                                          ".#.",
                                          "..."});
    CHECK(grid.neighbors(Point{0, 0}) == std::vector<Point>{{0, 1}, {1, 0}});
    CHECK(grid.neighbors(Point{1, 0}) == std::vector<Point>{{0, 0}, {2, 0}});  // (1,1) is a wall
    CHECK(grid.neighbors(Point{2, 1}) == std::vector<Point>{{2, 0}, {2, 2}});

    const Grid open(3, 3);
    CHECK(open.neighbors(Point{1, 1}) == std::vector<Point>{{1, 0}, {1, 2}, {0, 1}, {2, 1}});
}
