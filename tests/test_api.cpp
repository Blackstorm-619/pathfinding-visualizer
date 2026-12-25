// Unit tests for pathd::Api: request validation and response shapes, no sockets.

#include "Api.h"

#include "pathcore/Search.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>

using pathd::Api;
using pathd::Json;
using pathd::Response;

namespace {

const std::string kMazesDir = std::string(PF_SOURCE_DIR) + "/mazes";

Api makeApi(const std::string& mazesDir = kMazesDir) { return Api(pathd::ApiConfig{mazesDir}); }

/// A small valid solve request: 6x4 grid with a wall column that forces a detour.
Json sampleGrid() {
    return Json{{"width", 6},
                {"height", 4},
                {"walls", Json::array({{2, 0}, {2, 1}, {2, 2}})},
                {"start", {0, 0}},
                {"end", {5, 0}}};
}

Json withAlgorithm(Json grid, const char* algorithm) {
    grid["algorithm"] = algorithm;
    return grid;
}

void checkError(const Response& r, int status, const std::string& fragment) {
    CHECK(r.status == status);
    REQUIRE(r.body.contains("error"));
    const std::string message = r.body["error"].get<std::string>();
    CHECK_FALSE(message.empty());
    CHECK_MESSAGE(message.find(fragment) != std::string::npos, "message was: " << message);
}

}  // namespace

TEST_CASE("health and algorithms") {
    const Api api = makeApi();

    const Response health = api.health();
    CHECK(health.status == 200);
    CHECK(health.body["status"] == "ok");
    CHECK(health.body["service"] == "pathd");
    CHECK_FALSE(health.body["version"].get<std::string>().empty());

    const Response algorithms = api.algorithms();
    CHECK(algorithms.status == 200);
    REQUIRE(algorithms.body.is_array());
    REQUIRE(algorithms.body.size() == 4);
    CHECK(algorithms.body[0]["id"] == "dijkstra");
    CHECK(algorithms.body[1]["id"] == "astar");
    CHECK(algorithms.body[1]["name"] == "A*");
    CHECK(algorithms.body[2]["id"] == "bfs");
    CHECK(algorithms.body[3]["id"] == "dfs");
    CHECK(algorithms.body[0]["optimal"] == true);
    CHECK(algorithms.body[3]["optimal"] == false);
    for (const auto& a : algorithms.body) CHECK_FALSE(a["description"].get<std::string>().empty());
}

TEST_CASE("solve returns the wire-format result") {
    const Api api = makeApi();
    for (const char* id : {"dijkstra", "astar", "bfs", "dfs"}) {
        INFO(id);
        const Response r = api.solve(withAlgorithm(sampleGrid(), id).dump());
        REQUIRE(r.status == 200);
        CHECK(r.body["algorithm"] == id);
        CHECK(r.body["found"] == true);
        const Json& path = r.body["path"];
        const Json& visited = r.body["visited"];
        CHECK(path.front() == Json::array({0, 0}));
        CHECK(path.back() == Json::array({5, 0}));
        CHECK(r.body["stats"]["pathLength"] == path.size() - 1);
        CHECK(r.body["stats"]["visitedCount"] == visited.size());
        CHECK(r.body["stats"]["elapsedMs"].get<double>() >= 0.0);
        if (std::string(id) != "dfs") CHECK(r.body["stats"]["pathLength"] == 11);  // around the wall
    }
}

TEST_CASE("solve: walls are optional and markers win over walls") {
    const Api api = makeApi();
    Json grid = withAlgorithm(sampleGrid(), "bfs");
    grid.erase("walls");
    CHECK(api.solve(grid.dump()).body["stats"]["pathLength"] == 5);

    grid["walls"] = Json::array({{0, 0}, {5, 0}});  // walls under both markers
    const Response r = api.solve(grid.dump());
    REQUIRE(r.status == 200);
    CHECK(r.body["found"] == true);
}

TEST_CASE("solve: unreachable end gives found=false, not an error") {
    const Api api = makeApi();
    Json grid = withAlgorithm(sampleGrid(), "astar");
    grid["walls"] = Json::array({{2, 0}, {2, 1}, {2, 2}, {2, 3}});
    const Response r = api.solve(grid.dump());
    CHECK(r.status == 200);
    CHECK(r.body["found"] == false);
    CHECK(r.body["path"].empty());
    CHECK(r.body["stats"]["visitedCount"] == 8);  // the 2x4 region left of the wall
}

TEST_CASE("compare runs every algorithm on the same grid") {
    const Api api = makeApi();
    const Response r = api.compare(sampleGrid().dump());
    REQUIRE(r.status == 200);
    const Json& results = r.body["results"];
    REQUIRE(results.size() == 4);
    CHECK(results[0]["algorithm"] == "dijkstra");
    CHECK(results[3]["algorithm"] == "dfs");
    for (std::size_t i = 0; i < 3; ++i) CHECK(results[i]["stats"]["pathLength"] == 11);
    CHECK(results[1]["stats"]["visitedCount"].get<int>() <= results[0]["stats"]["visitedCount"].get<int>());
}

TEST_CASE("solve rejects invalid requests with 400 and a specific message") {
    const Api api = makeApi();
    struct Case {
        const char* name;
        std::string body;
        const char* fragment;
    };
    const auto mutate = [](auto&& change) {
        Json j = withAlgorithm(sampleGrid(), "bfs");
        change(j);
        return j.dump();
    };
    const Case cases[] = {
        {"not JSON", "{not json", "not valid JSON"},
        {"not an object", "[1, 2, 3]", "JSON object"},
        {"missing algorithm", sampleGrid().dump(), "Missing field 'algorithm'"},
        {"algorithm not a string", mutate([](Json& j) { j["algorithm"] = 3; }), "'algorithm' must be a string"},
        {"unknown algorithm", mutate([](Json& j) { j["algorithm"] = "greedy"; }), "Unknown algorithm 'greedy'"},
        {"missing width", mutate([](Json& j) { j.erase("width"); }), "Missing field 'width'"},
        {"width as string", mutate([](Json& j) { j["width"] = "6"; }), "'width' must be an integer"},
        {"width fractional", mutate([](Json& j) { j["width"] = 6.5; }), "'width' must be an integer"},
        {"width too small", mutate([](Json& j) { j["width"] = 1; }), "'width' must be between 2 and 200"},
        {"height too large", mutate([](Json& j) { j["height"] = 201; }), "'height' must be between 2 and 200"},
        {"width negative", mutate([](Json& j) { j["width"] = -6; }), "'width' must be between"},
        {"width huge", mutate([](Json& j) { j["width"] = 18446744073709551615ULL; }), "'width' must be between"},
        {"walls not an array", mutate([](Json& j) { j["walls"] = "none"; }), "'walls' must be an array"},
        {"wall not a pair", mutate([](Json& j) { j["walls"] = Json::array({Json::array({1})}); }),
         "'walls[0]' must be an [x, y] array"},
        {"wall non-integer", mutate([](Json& j) { j["walls"] = Json::array({Json::array({"a", 1})}); }),
         "'walls[0]' must contain two integers"},
        {"wall out of bounds", mutate([](Json& j) { j["walls"] = Json::array({{1, 1}, {6, 0}}); }),
         "'walls[1][0]' must be between 0 and 5"},
        {"too many walls", mutate([](Json& j) { j["walls"] = Json::array(); for (int i = 0; i < 25; ++i) j["walls"].push_back({0, 1}); }),
         "more entries than the grid has cells"},
        {"missing start", mutate([](Json& j) { j.erase("start"); }), "Missing field 'start'"},
        {"end out of bounds", mutate([](Json& j) { j["end"] = {5, 4}; }), "'end[1]' must be between 0 and 3"},
        {"start equals end", mutate([](Json& j) { j["end"] = {0, 0}; }), "must be different cells"},
    };
    for (const Case& c : cases) {
        INFO(std::string(c.name));
        checkError(api.solve(c.body), 400, c.fragment);
    }
}

TEST_CASE("oversized bodies are rejected with 413") {
    const Api api = makeApi();
    const std::string huge(pathd::kMaxBodyBytes + 1, ' ');
    checkError(api.solve(huge), 413, "too large");
    checkError(api.compare(huge), 413, "too large");
}

TEST_CASE("generate: deterministic per seed and solvable") {
    const Api api = makeApi();
    const Json request{{"width", 31}, {"height", 21}, {"seed", 42}, {"loops", 0.2}};
    const Response a = api.generateMaze(request.dump());
    const Response b = api.generateMaze(request.dump());
    REQUIRE(a.status == 200);
    CHECK(a.body == b.body);
    CHECK(a.body["seed"] == 42);
    CHECK(a.body["loops"] == 0.2);
    CHECK(a.body["width"] == 31);
    CHECK(a.body["start"] == Json::array({0, 0}));
    CHECK(a.body["end"] == Json::array({30, 20}));

    // The generated maze is a valid solve request as-is (round trip).
    Json solveRequest = a.body;
    solveRequest["algorithm"] = "astar";
    const Response solved = api.solve(solveRequest.dump());
    REQUIRE(solved.status == 200);
    CHECK(solved.body["found"] == true);
}

TEST_CASE("generate: defaults and validation") {
    const Api api = makeApi();
    const Response r = api.generateMaze(Json{{"width", 11}, {"height", 11}}.dump());
    REQUIRE(r.status == 200);
    CHECK(r.body["seed"].is_number_unsigned());  // random seed is reported for reproducibility
    CHECK(r.body["loops"] == 0.1);

    checkError(api.generateMaze(Json{{"width", 4}, {"height", 11}}.dump()), 400, "'width' must be between 5 and 200");
    checkError(api.generateMaze(Json{{"width", 11}, {"height", 201}}.dump()), 400, "'height' must be between 5 and 200");
    checkError(api.generateMaze(Json{{"width", 11}, {"height", 11}, {"seed", -1}}.dump()), 400, "'seed' must be between 0 and 4294967295");
    checkError(api.generateMaze(Json{{"width", 11}, {"height", 11}, {"seed", 4294967296LL}}.dump()), 400, "'seed'");
    checkError(api.generateMaze(Json{{"width", 11}, {"height", 11}, {"loops", 1.5}}.dump()), 400, "'loops' must be between 0 and 1");
    checkError(api.generateMaze(Json{{"width", 11}, {"height", 11}, {"loops", "lots"}}.dump()), 400, "'loops' must be a number");
    checkError(api.generateMaze("nope"), 400, "not valid JSON");
}

TEST_CASE("bundled mazes are listed and served") {
    const Api api = makeApi();
    const Response list = api.listMazes();
    REQUIRE(list.status == 200);
    bool found = false;
    for (const auto& m : list.body["mazes"]) {
        if (m["name"] == "maze1") {
            found = true;
            CHECK(m["width"] == 100);
            CHECK(m["height"] == 80);
        }
    }
    CHECK(found);

    const Response maze = api.getMaze("maze1");
    REQUIRE(maze.status == 200);
    CHECK(maze.body["name"] == "maze1");
    CHECK(maze.body["width"] == 100);

    Json solveRequest = maze.body;
    solveRequest["algorithm"] = "bfs";
    const Response solved = api.solve(solveRequest.dump());
    REQUIRE(solved.status == 200);
    CHECK(solved.body["stats"]["pathLength"] == 160);
}

TEST_CASE("maze names are validated: no path traversal") {
    const Api api = makeApi();
    for (const char* bad : {"", "../secret", "..", "maze1.txt", "a/b", "a\\b", "C:maze", "with space"}) {
        INFO("name: '" << bad << "'");
        checkError(api.getMaze(bad), 400, "Invalid maze name");
    }
    checkError(api.getMaze(std::string(65, 'a')), 400, "Invalid maze name");
    checkError(api.getMaze("does-not-exist"), 404, "not found");

    CHECK(pathd::isValidMazeName("maze1"));
    CHECK(pathd::isValidMazeName("My_Maze-2"));
    CHECK(pathd::isValidMazeName(std::string(64, 'z')));
}

TEST_CASE("unusable maze files are skipped in listings and reported on access") {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "pathd_test_mazes";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const auto write = [&](const char* name, const char* text) { std::ofstream(dir / name) << text; };
    write("good.txt", "3 3\n2 0 0\n0 1 0\n0 0 3\n");
    write("broken.txt", "3 3\n2 0\n");
    std::string wide = "201 2\n";  // a valid maze, but wider than the API's 200-cell limit
    for (int i = 0; i < 201 * 2; ++i) wide += "0 ";
    write("wide.txt", wide.c_str());
    write("bad name.txt", "2 2\n2 0\n0 3\n");
    write("notes.md", "not a maze");

    const Api api = makeApi(dir.string());
    const Response list = api.listMazes();
    REQUIRE(list.status == 200);
    REQUIRE(list.body["mazes"].size() == 1);
    CHECK(list.body["mazes"][0]["name"] == "good");

    CHECK(api.getMaze("good").status == 200);
    checkError(api.getMaze("broken"), 500, "is invalid");
    checkError(api.getMaze("wide"), 500, "exceeds the API size limit");

    const Api missing = makeApi((dir / "nope").string());
    CHECK(missing.listMazes().body["mazes"].empty());

    fs::remove_all(dir);
}
