#include "Visualizer.h"
#include "pathcore/Grid.h"

#include <SFML/Window/VideoMode.hpp>

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace {

constexpr int kDefaultWidth = 100;
constexpr int kDefaultHeight = 80;
constexpr int kMinDimension = 2;
constexpr int kMaxDimension = 500;
constexpr int kPreferredCellSize = 10;
constexpr int kMinCellSize = 2;
constexpr int kMinWindowWidth = 320;

constexpr int kExitOk = 0;
constexpr int kExitError = 1;
constexpr int kExitUsage = 2;

constexpr const char* kRelativeMazePath = "mazes/maze1.txt";
#ifndef PF_DEFAULT_MAZE_PATH
#define PF_DEFAULT_MAZE_PATH "mazes/maze1.txt"
#endif

struct Options {
    int width = kDefaultWidth;
    int height = kDefaultHeight;
    std::optional<std::string> mazePath;
    bool help = false;
};

void printUsage(std::ostream& out) {
    out << "Usage: PathfindingVisualizer [width height] [--maze PATH]\n"
        << "  width, height  Grid size in cells, " << kMinDimension << ".." << kMaxDimension
        << " (default " << kDefaultWidth << " " << kDefaultHeight << ")\n"
        << "  --maze PATH    Maze file used by the L (load) and S (save) keys\n"
        << "                 (default: ./" << kRelativeMazePath << " if present, else the repo copy)\n"
        << "  -h, --help     Show this help\n";
}

void printControls() {
    std::cout << "\nControls:\n"
              << "  Left Click           - Toggle wall\n"
              << "  Right Click          - Set start\n"
              << "  Shift+Right / Middle - Set end\n"
              << "  D / A / B / F        - Run Dijkstra / A* / BFS / DFS\n"
              << "  C                    - Clear search results (keep walls)\n"
              << "  R                    - Reset grid\n"
              << "  L / S                - Load / save maze file\n"
              << "  Up / Down            - Faster / slower replay\n"
              << std::endl;
}

/// Parse a whole string as a base-10 int; rejects empty input, junk and overflow.
std::optional<int> parseInt(std::string_view text) {
    const std::string s(text);
    if (s.empty()) return std::nullopt;
    char* end = nullptr;
    errno = 0;
    const long value = std::strtol(s.c_str(), &end, 10);
    if (end != s.c_str() + s.size() || errno == ERANGE || value < INT_MIN || value > INT_MAX) {
        return std::nullopt;
    }
    return static_cast<int>(value);
}

/// @return Parsed options, or std::nullopt after printing an error.
std::optional<Options> parseArgs(int argc, char* argv[]) {
    Options options;
    std::optional<int> dims[2];
    int positional = 0;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            options.help = true;
        } else if (arg == "--maze") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --maze needs a file path\n";
                return std::nullopt;
            }
            options.mazePath = argv[++i];
        } else if (positional < 2) {
            dims[positional] = parseInt(arg);
            if (!dims[positional]) {
                std::cerr << "Error: '" << arg << "' is not a whole number\n";
                return std::nullopt;
            }
            ++positional;
        } else {
            std::cerr << "Error: unexpected argument '" << arg << "'\n";
            return std::nullopt;
        }
    }

    if (positional == 1) {
        std::cerr << "Error: give both width and height, or neither\n";
        return std::nullopt;
    }
    if (positional == 2) {
        for (const auto& d : dims) {
            if (*d < kMinDimension || *d > kMaxDimension) {
                std::cerr << "Error: grid size must be between " << kMinDimension << " and "
                          << kMaxDimension << " (got " << *dims[0] << "x" << *dims[1] << ")\n";
                return std::nullopt;
            }
        }
        options.width = *dims[0];
        options.height = *dims[1];
    }
    return options;
}

/// Maze file for L/S: --maze if given, else ./mazes/maze1.txt when it exists
/// (running from the repo root), else the copy in the source tree, so the keys
/// also work when launched from build/<preset>/.
std::string resolveMazePath(const Options& options) {
    if (options.mazePath) return *options.mazePath;
    std::error_code ec;
    if (std::filesystem::exists(kRelativeMazePath, ec)) return kRelativeMazePath;
    return PF_DEFAULT_MAZE_PATH;
}

/// Cell size that fits the grid on the desktop: kPreferredCellSize normally,
/// larger for narrow grids (Windows enforces a minimum title-bar window width,
/// and a wider window than requested would stretch the grid and skew clicks).
int chooseCellSize(int width, int height) {
    const sf::Vector2u desktop = sf::VideoMode::getDesktopMode().size;
    const int usableW = static_cast<int>(desktop.x) * 9 / 10;   // leave room for decorations
    const int usableH = static_cast<int>(desktop.y) * 85 / 100; // and the taskbar
    const int fit = std::min(usableW / width, usableH / height);
    const int preferred = std::max(kPreferredCellSize, (kMinWindowWidth + width - 1) / width);
    return std::min(preferred, fit);
}

}  // namespace

int main(int argc, char* argv[]) {
    const std::optional<Options> options = parseArgs(argc, argv);
    if (!options) {
        printUsage(std::cerr);
        return kExitUsage;
    }
    if (options->help) {
        printUsage(std::cout);
        printControls();
        return kExitOk;
    }

    try {
        const int cellSize = chooseCellSize(options->width, options->height);
        if (cellSize < kMinCellSize) {
            std::cerr << "Error: a " << options->width << "x" << options->height
                      << " grid does not fit on this screen; try a smaller size\n";
            return kExitUsage;
        }

        const std::string mazePath = resolveMazePath(*options);
        pathcore::Grid grid(options->width, options->height);
        Visualizer visualizer(grid, cellSize, mazePath);

        std::cout << "=== Pathfinding Visualizer ===\n"
                  << "Grid size: " << options->width << "x" << options->height
                  << " (cell size " << cellSize << " px)\n"
                  << "Maze file: " << mazePath << '\n';
        printControls();

        visualizer.run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return kExitError;
    }

    return kExitOk;
}
