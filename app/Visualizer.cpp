#include "Visualizer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>

using pathcore::Algorithm;
using pathcore::CellType;
using pathcore::Point;

namespace {

const sf::Color kColorEmpty = sf::Color::White;
const sf::Color kColorWall = sf::Color::Black;
const sf::Color kColorStart = sf::Color::Green;
const sf::Color kColorEnd = sf::Color::Red;
const sf::Color kColorVisited(173, 216, 230);
const sf::Color kColorPath = sf::Color::Yellow;
const sf::Color kColorGridLines(200, 200, 200);

constexpr const char* kTitle = "Pathfinding Visualizer";

/// Visited cells revealed per frame at each speed level (60 fps).
constexpr std::array<std::size_t, Visualizer::kSpeedLevels> kVisitedPerFrame{
    1, 2, 4, 6, 10, 16, 25, 40, 64, 100};

/// The path is always drawn within about this many frames, however long it is.
constexpr std::size_t kMaxPathFrames = 90;

sf::Vector2u windowSizeFor(const pathcore::Grid& grid, int cellSize) {
    return {static_cast<unsigned int>(grid.width() * cellSize),
            static_cast<unsigned int>(grid.height() * cellSize)};
}

}  // namespace

Visualizer::Visualizer(pathcore::Grid& gridRef, int cellSizePx, std::string mazeFile)
    : grid(gridRef),
      cellSize(std::max(1, cellSizePx)),
      mazePath(std::move(mazeFile)),
      window(sf::VideoMode(windowSizeFor(gridRef, cellSize)), kTitle, sf::Style::Titlebar | sf::Style::Close),
      cells(sf::PrimitiveType::Triangles, gridRef.cellCount() * 6),
      overlay(gridRef.cellCount(), Overlay::None) {
    window.setFramerateLimit(60);
    buildGeometry();
}

Point Visualizer::defaultStart(const pathcore::Grid& g) noexcept {
    return Point{std::min(5, (g.width() - 1) / 3), std::min(5, (g.height() - 1) / 3)};
}

Point Visualizer::defaultEnd(const pathcore::Grid& g) noexcept {
    return Point{g.width() - 1 - std::min(4, (g.width() - 1) / 3),
                 g.height() - 1 - std::min(4, (g.height() - 1) / 3)};
}

void Visualizer::run() {
    if (!grid.start() || !grid.end()) {
        placeDefaultMarkers();
    }
    updateTitle();

    while (window.isOpen()) {
        while (const std::optional event = window.pollEvent()) {
            handleEvent(*event);
        }
        update();
        render();
    }
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

void Visualizer::handleEvent(const sf::Event& event) {
    if (event.is<sf::Event::Closed>()) {
        window.close();
    } else if (const auto* mouse = event.getIf<sf::Event::MouseButtonPressed>()) {
        handleMouse(*mouse);
    } else if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        handleKey(key->code);
    }
}

void Visualizer::handleMouse(const sf::Event::MouseButtonPressed& mouse) {
    const Point cell{mouse.position.x / cellSize, mouse.position.y / cellSize};
    if (!grid.inBounds(cell)) return;

    const bool shift = sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift) ||
                       sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RShift);

    bool changed = false;
    switch (mouse.button) {
        case sf::Mouse::Button::Left:
            changed = grid.toggleWall(cell);
            break;
        case sf::Mouse::Button::Right:
            changed = shift ? grid.setEnd(cell) : grid.setStart(cell);
            break;
        case sf::Mouse::Button::Middle:
            changed = grid.setEnd(cell);
            break;
        default:
            break;
    }

    // Results for the old layout would be misleading once the grid changes.
    if (changed && (isAnimating || lastAlgorithm)) {
        resetVisualization();
        updateTitle();
    }
}

void Visualizer::handleKey(sf::Keyboard::Key key) {
    switch (key) {
        case sf::Keyboard::Key::D: runAlgorithm(Algorithm::Dijkstra); break;
        case sf::Keyboard::Key::A: runAlgorithm(Algorithm::AStar); break;
        case sf::Keyboard::Key::B: runAlgorithm(Algorithm::BFS); break;
        case sf::Keyboard::Key::F: runAlgorithm(Algorithm::DFS); break;
        case sf::Keyboard::Key::C:
            resetVisualization();
            updateTitle();
            break;
        case sf::Keyboard::Key::R:
            resetVisualization();
            grid.reset();
            placeDefaultMarkers();
            updateTitle();
            break;
        case sf::Keyboard::Key::Up:
            speedLevel = std::min(kSpeedLevels, speedLevel + 1);
            updateTitle();
            break;
        case sf::Keyboard::Key::Down:
            speedLevel = std::max(1, speedLevel - 1);
            updateTitle();
            break;
        case sf::Keyboard::Key::L: loadMaze(); break;
        case sf::Keyboard::Key::S: saveMaze(); break;
        default: break;
    }
}

// ---------------------------------------------------------------------------
// Search and replay
// ---------------------------------------------------------------------------

void Visualizer::runAlgorithm(Algorithm algorithm) {
    resetVisualization();
    lastAlgorithm = algorithm;
    lastResult = pathcore::solve(grid, algorithm);
    isAnimating = true;
    updateTitle();

    if (!grid.start() || !grid.end()) {
        std::cout << "Set both a start and an end cell first." << std::endl;
    } else if (!lastResult.found) {
        std::cout << pathcore::displayName(algorithm) << ": no path exists ("
                  << lastResult.stats.visitedCount << " cells explored)." << std::endl;
    }
}

std::size_t Visualizer::visitedPerFrame() const noexcept {
    return kVisitedPerFrame[static_cast<std::size_t>(speedLevel - 1)];
}

std::size_t Visualizer::pathPerFrame() const noexcept {
    const std::size_t byLength = (lastResult.path.size() + kMaxPathFrames - 1) / kMaxPathFrames;
    return std::max<std::size_t>({1, visitedPerFrame() / 4, byLength});
}

void Visualizer::update() {
    if (!isAnimating) return;

    const auto& visited = lastResult.visited;
    const auto& path = lastResult.path;

    if (revealedVisited < visited.size()) {
        const std::size_t until = std::min(visited.size(), revealedVisited + visitedPerFrame());
        for (; revealedVisited < until; ++revealedVisited) {
            overlay[grid.index(visited[revealedVisited])] = Overlay::Visited;
        }
    } else if (revealedPath < path.size()) {
        const std::size_t until = std::min(path.size(), revealedPath + pathPerFrame());
        for (; revealedPath < until; ++revealedPath) {
            overlay[grid.index(path[revealedPath])] = Overlay::Path;
        }
    } else {
        isAnimating = false;
        updateTitle();
    }
}

void Visualizer::resetVisualization() {
    std::fill(overlay.begin(), overlay.end(), Overlay::None);
    lastAlgorithm.reset();
    lastResult = pathcore::SearchResult{};
    revealedVisited = 0;
    revealedPath = 0;
    isAnimating = false;
}

// ---------------------------------------------------------------------------
// Grid editing helpers
// ---------------------------------------------------------------------------

void Visualizer::placeDefaultMarkers() {
    // Defaults are distinct, but a loaded maze may already occupy one of them.
    if (!grid.start() && !grid.setStart(defaultStart(grid))) grid.setStart(defaultEnd(grid));
    if (!grid.end() && !grid.setEnd(defaultEnd(grid))) grid.setEnd(defaultStart(grid));
}

void Visualizer::loadMaze() {
    std::string error;
    std::optional<pathcore::Grid> loaded = pathcore::Grid::loadFile(mazePath, &error);
    if (!loaded) {
        std::cout << "Failed to load " << mazePath << ": " << error << std::endl;
        return;
    }
    if (loaded->width() != grid.width() || loaded->height() != grid.height()) {
        std::cout << "Failed to load " << mazePath << ": maze is " << loaded->width() << "x"
                  << loaded->height() << " but the grid is " << grid.width() << "x" << grid.height()
                  << " (restart with: PathfindingVisualizer " << loaded->width() << " "
                  << loaded->height() << ")" << std::endl;
        return;
    }
    resetVisualization();
    grid = std::move(*loaded);
    placeDefaultMarkers();
    updateTitle();
    std::cout << "Maze loaded from " << mazePath << std::endl;
}

void Visualizer::saveMaze() {
    if (grid.saveFile(mazePath)) {
        std::cout << "Maze saved to " << mazePath << std::endl;
    } else {
        std::cout << "Failed to save maze to " << mazePath << std::endl;
    }
}

void Visualizer::updateTitle() {
    std::ostringstream title;
    title << kTitle;
    if (lastAlgorithm) {
        title << " - " << pathcore::displayName(*lastAlgorithm) << ": ";
        if (isAnimating) {
            title << "searching...";
        } else if (lastResult.found) {
            title << lastResult.stats.visitedCount << " visited, path " << lastResult.stats.pathLength
                  << " (" << std::fixed << std::setprecision(2) << lastResult.stats.elapsedMs << " ms)";
        } else {
            title << "no path (" << lastResult.stats.visitedCount << " visited)";
        }
    }
    title << " | speed " << speedLevel << "/" << kSpeedLevels;
    window.setTitle(title.str());
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

void Visualizer::buildGeometry() {
    // Leave a 1px gap between cells (showing the grid-line background) unless
    // cells are too small for that to look good.
    const float gap = cellSize >= 4 ? 1.0f : 0.0f;
    const float size = static_cast<float>(cellSize) - gap;

    for (std::size_t i = 0; i < grid.cellCount(); ++i) {
        const Point p = grid.point(i);
        const float left = static_cast<float>(p.x * cellSize);
        const float top = static_cast<float>(p.y * cellSize);
        const sf::Vector2f tl{left, top};
        const sf::Vector2f tr{left + size, top};
        const sf::Vector2f bl{left, top + size};
        const sf::Vector2f br{left + size, top + size};

        sf::Vertex* v = &cells[i * 6];
        v[0].position = tl; v[1].position = tr; v[2].position = bl;
        v[3].position = bl; v[4].position = tr; v[5].position = br;
    }
}

sf::Color Visualizer::colorFor(Point p, std::size_t index) const {
    switch (grid.cellType(p)) {
        case CellType::Start: return kColorStart;
        case CellType::End:   return kColorEnd;
        case CellType::Wall:  return kColorWall;
        case CellType::Empty: break;
    }
    switch (overlay[index]) {
        case Overlay::Path:    return kColorPath;
        case Overlay::Visited: return kColorVisited;
        case Overlay::None:    break;
    }
    return kColorEmpty;
}

void Visualizer::render() {
    for (std::size_t i = 0; i < grid.cellCount(); ++i) {
        const sf::Color color = colorFor(grid.point(i), i);
        sf::Vertex* v = &cells[i * 6];
        for (int k = 0; k < 6; ++k) v[k].color = color;
    }

    window.clear(kColorGridLines);
    window.draw(cells);
    window.display();
}
