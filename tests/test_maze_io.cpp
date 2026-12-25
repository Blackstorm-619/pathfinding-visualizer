#include "TestHelpers.h"

#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <string>

using pathcore::CellType;
using pathcore::Grid;
using pathcore::Point;
using testutil::parse;
using testutil::toText;

TEST_CASE("save writes the documented format") {
    const Grid grid = testutil::gridFrom({"S#.",
                                          ".#E"});
    CHECK(toText(grid) == "3 2\n2 1 0 \n0 1 3 \n");
}

TEST_CASE("save/load round-trips walls and markers") {
    std::mt19937 rng(99);
    for (int trial = 0; trial < 50; ++trial) {
        const Grid original = testutil::randomGrid(rng, 1 + trial % 17 + 1, 2 + trial % 11, 0.3);
        INFO("trial " << trial);
        const auto parsed_loaded = parse(toText(original));
        const auto& loaded = parsed_loaded.grid;
        const auto& error = parsed_loaded.error;
        REQUIRE_MESSAGE(loaded, error);
        CHECK(loaded->width() == original.width());
        CHECK(loaded->height() == original.height());
        CHECK(loaded->start() == original.start());
        CHECK(loaded->end() == original.end());
        CHECK(toText(*loaded) == toText(original));
    }
}

TEST_CASE("missing markers round-trip as missing") {
    Grid grid(3, 2);
    grid.setWall(Point{1, 0}, true);
    const auto parsed_loaded = parse(toText(grid));
    const auto& loaded = parsed_loaded.grid;
    const auto& error = parsed_loaded.error;
    REQUIRE_MESSAGE(loaded, error);
    CHECK_FALSE(loaded->start().has_value());
    CHECK_FALSE(loaded->end().has_value());
    CHECK(loaded->isWall(Point{1, 0}));

    Grid onlyEnd(2, 2);
    onlyEnd.setEnd(Point{1, 1});
    const auto parsed_loadedEnd = parse(toText(onlyEnd));
    const auto& loadedEnd = parsed_loadedEnd.grid;
    const auto& error2 = parsed_loadedEnd.error;
    REQUIRE_MESSAGE(loadedEnd, error2);
    CHECK_FALSE(loadedEnd->start().has_value());
    CHECK(loadedEnd->end() == Point{1, 1});
}

TEST_CASE("legacy path/visited values (4, 5) load as empty") {
    const auto parsed_grid = parse("3 2\n0 1 2\n3 5 4\n");
    const auto& grid = parsed_grid.grid;
    const auto& error = parsed_grid.error;
    REQUIRE_MESSAGE(grid, error);
    CHECK(grid->cellType(Point{0, 1}) == CellType::End);
    CHECK(grid->cellType(Point{1, 1}) == CellType::Empty);
    CHECK(grid->cellType(Point{2, 1}) == CellType::Empty);
    // Saving normalizes them away.
    CHECK(toText(*grid) == "3 2\n0 1 2 \n3 0 0 \n");
}

TEST_CASE("whitespace layout is flexible") {
    SUBCASE("CRLF line endings") {
        const auto parsed_grid = parse("2 2\r\n2 0\r\n0 3\r\n");
        const auto& grid = parsed_grid.grid;
        const auto& error = parsed_grid.error;
        REQUIRE_MESSAGE(grid, error);
        CHECK(grid->end() == Point{1, 1});
    }
    SUBCASE("tabs, extra blank lines, no trailing newline") {
        const auto parsed_grid = parse("2\t2\n\n2\t1\n1 3");
        const auto& grid = parsed_grid.grid;
        const auto& error = parsed_grid.error;
        REQUIRE_MESSAGE(grid, error);
        CHECK(grid->isWall(Point{1, 0}));
        CHECK(grid->isWall(Point{0, 1}));
    }
    SUBCASE("all values on one line") {
        const auto parsed_grid = parse("2 2 2 0 0 3");
        const auto& grid = parsed_grid.grid;
        const auto& error = parsed_grid.error;
        REQUIRE_MESSAGE(grid, error);
        CHECK(grid->start() == Point{0, 0});
    }
}

TEST_CASE("malformed maze files are rejected with a useful message") {
    struct Case {
        const char* name;
        const char* text;
        const char* expectedInMessage;
    };
    const Case cases[] = {
        {"empty input", "", "header"},
        {"header only width", "3", "header"},
        {"non-numeric header", "three 2\n", "header"},
        {"zero width", "0 5\n", "dimensions"},
        {"negative height", "5 -2\n", "dimensions"},
        {"too large", "100000 100000\n", "dimensions"},
        {"truncated", "3 2\n0 1 2\n3 0\n", "end of file"},
        {"non-numeric cell", "3 2\n0 x 2\n3 0 0\n", "Non-numeric"},
        {"value too high", "3 2\n0 1 2\n3 0 9\n", "Invalid cell value 9"},
        {"negative value", "3 2\n0 1 2\n3 0 -1\n", "Invalid cell value -1"},
        {"two starts", "3 2\n2 1 2\n3 0 0\n", "Multiple start"},
        {"two ends", "3 2\n0 3 2\n3 0 0\n", "Multiple end"},
        {"extra rows", "3 2\n0 1 2\n3 0 0\n0 0 0\n", "Unexpected data"},
        {"trailing junk", "2 2\n2 0\n0 3\nhello\n", "Unexpected data"},
    };

    for (const Case& c : cases) {
        INFO(std::string(c.name));
        const auto parsed_grid = parse(c.text);
        const auto& grid = parsed_grid.grid;
        const auto& error = parsed_grid.error;
        CHECK_FALSE(grid.has_value());
        CHECK_FALSE(error.empty());
        CHECK_MESSAGE(error.find(c.expectedInMessage) != std::string::npos, "message was: " << error);
    }
}

TEST_CASE("error output is optional") {
    std::istringstream bad("3 2\n0 9\n");
    CHECK_FALSE(Grid::load(bad).has_value());  // no error pointer: must not crash
    CHECK_FALSE(Grid::loadFile("this/file/does/not/exist.txt").has_value());
}

TEST_CASE("loadFile reports a missing file") {
    std::string error;
    CHECK_FALSE(Grid::loadFile("this/file/does/not/exist.txt", &error).has_value());
    CHECK(error.find("Could not open") != std::string::npos);
}

TEST_CASE("saveFile/loadFile round-trip through the filesystem") {
    const auto path = std::filesystem::temp_directory_path() / "pathcore_test_roundtrip.txt";
    const Grid grid = testutil::gridFrom({"S..#",
                                          ".#..",
                                          "...E"});
    REQUIRE(grid.saveFile(path.string()));

    std::string error;
    const auto loaded = Grid::loadFile(path.string(), &error);
    std::filesystem::remove(path);
    REQUIRE_MESSAGE(loaded, error);
    CHECK(toText(*loaded) == toText(grid));
}

TEST_CASE("bundled sample maze stays loadable") {
    const std::string path = std::string(PF_SOURCE_DIR) + "/mazes/maze1.txt";
    std::string error;
    const auto grid = Grid::loadFile(path, &error);
    REQUIRE_MESSAGE(grid, error);
    CHECK(grid->width() == 100);
    CHECK(grid->height() == 80);
    REQUIRE(grid->start());
    REQUIRE(grid->end());

    const auto result = pathcore::bfs(*grid);
    CHECK(result.found);
    CHECK(result.stats.pathLength == 160);
    testutil::checkResultInvariants(*grid, result);
}
