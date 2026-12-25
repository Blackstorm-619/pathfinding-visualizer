#include "Visualizer.h"

#include <algorithm>
#include <iostream>
#include <optional>

using pathcore::Algorithm;
using pathcore::CellType;
using pathcore::Point;

namespace {
constexpr const char* kMazePath = "mazes/maze1.txt";
}

Visualizer::Visualizer(pathcore::Grid& gridRef, int cellSizePx, int width, int height)
    : grid(gridRef),
      cellSize(cellSizePx),
      window(sf::VideoMode({static_cast<unsigned int>(width), static_cast<unsigned int>(height)}), "Pathfinding Visualizer"),
      overlay(gridRef.cellCount(), Overlay::None),
      isAnimating(false), animationSpeed(10), currentFrameIndex(0) {

    colorEmpty = sf::Color::White;
    colorWall = sf::Color::Black;
    colorStart = sf::Color::Green;
    colorEnd = sf::Color::Red;
    colorVisited = sf::Color(173, 216, 230);
    colorPath = sf::Color::Yellow;
    colorGrid = sf::Color(200, 200, 200);

    window.setFramerateLimit(60);
}

void Visualizer::run() {
    placeDefaultMarkers();

    while (window.isOpen()) {
        handleInput();
        update();
        render();
    }
}

void Visualizer::placeDefaultMarkers() {
    grid.setStart(Point{5, 5});
    grid.setEnd(Point{grid.width() - 5, grid.height() - 5});
}

void Visualizer::handleInput() {
    while (const std::optional event = window.pollEvent()) {
        if (event->is<sf::Event::Closed>()) {
            window.close();
        }
        else if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>()) {
            const Point cell{mousePressed->position.x / cellSize, mousePressed->position.y / cellSize};

            if (grid.inBounds(cell)) {
                if (mousePressed->button == sf::Mouse::Button::Left) {
                    // Cells showing search results are not editable until cleared.
                    if (overlay[grid.index(cell)] == Overlay::None) {
                        grid.toggleWall(cell);
                    }
                }
                else if (mousePressed->button == sf::Mouse::Button::Right) {
                    grid.setStart(cell);
                }
            }
        }
        else if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>()) {
            switch (keyPressed->code) {
                case sf::Keyboard::Key::D:
                    runAlgorithm(Algorithm::Dijkstra);
                    break;
                case sf::Keyboard::Key::A:
                    runAlgorithm(Algorithm::AStar);
                    break;
                case sf::Keyboard::Key::B:
                    runAlgorithm(Algorithm::BFS);
                    break;
                case sf::Keyboard::Key::F:
                    runAlgorithm(Algorithm::DFS);
                    break;
                case sf::Keyboard::Key::C:
                    resetVisualization();
                    break;
                case sf::Keyboard::Key::R:
                    resetVisualization();
                    grid.reset();
                    placeDefaultMarkers();
                    break;
                case sf::Keyboard::Key::Up:
                    animationSpeed = std::min(50, animationSpeed + 5);
                    break;
                case sf::Keyboard::Key::Down:
                    animationSpeed = std::max(1, animationSpeed - 5);
                    break;
                case sf::Keyboard::Key::L: {
                    std::optional<pathcore::Grid> loaded = pathcore::Grid::loadFile(kMazePath);
                    if (loaded && loaded->width() == grid.width() && loaded->height() == grid.height()) {
                        grid = std::move(*loaded);
                        resetVisualization();
                        std::cout << "Maze loaded from " << kMazePath << std::endl;
                    } else {
                        std::cout << "Failed to load maze (check dimensions match grid size)" << std::endl;
                    }
                    break;
                }
                case sf::Keyboard::Key::S:
                    if (grid.saveFile(kMazePath)) {
                        std::cout << "Maze saved to " << kMazePath << std::endl;
                    } else {
                        std::cout << "Failed to save maze" << std::endl;
                    }
                    break;
                default:
                    break;
            }
        }
    }
}

void Visualizer::update() {
    if (isAnimating) {
        animateAlgorithm();
    }
}

void Visualizer::render() {
    window.clear(sf::Color::White);
    drawGrid();
    drawUI();
    window.display();
}

void Visualizer::drawGrid() {
    for (int y = 0; y < grid.height(); ++y) {
        for (int x = 0; x < grid.width(); ++x) {
            drawCell(Point{x, y}, window);
        }
    }
}

void Visualizer::drawCell(Point p, sf::RenderWindow& target) {
    sf::Color cellColor = colorEmpty;

    const CellType type = grid.cellType(p);
    const Overlay mark = overlay[grid.index(p)];
    if (type == CellType::Start) {
        cellColor = colorStart;
    } else if (type == CellType::End) {
        cellColor = colorEnd;
    } else if (mark == Overlay::Path) {
        cellColor = colorPath;
    } else if (mark == Overlay::Visited) {
        cellColor = colorVisited;
    } else if (type == CellType::Wall) {
        cellColor = colorWall;
    }

    const float size = static_cast<float>(cellSize - 1);
    const sf::Vector2f position(static_cast<float>(p.x * cellSize), static_cast<float>(p.y * cellSize));

    sf::RectangleShape rect(sf::Vector2f(size, size));
    rect.setPosition(position);
    rect.setFillColor(cellColor);
    target.draw(rect);

    sf::RectangleShape border(sf::Vector2f(size, size));
    border.setPosition(position);
    border.setFillColor(sf::Color::Transparent);
    border.setOutlineColor(colorGrid);
    border.setOutlineThickness(0.5f);
    target.draw(border);
}

void Visualizer::drawUI() {
    // Reserved for future text/HUD rendering
}

void Visualizer::markOverlay(Point p, Overlay value) {
    overlay[grid.index(p)] = value;
}

void Visualizer::runAlgorithm(Algorithm algorithm) {
    if (isAnimating) return;

    resetVisualization();
    lastResult = pathcore::solve(grid, algorithm);

    // NOTE(M3): the original algorithms painted every visited/path cell
    // immediately, so the replay below never had a visible effect. That
    // behaviour is preserved here; M3 removes this pre-fill and fixes the replay.
    for (const Point p : lastResult.visited) markOverlay(p, Overlay::Visited);
    for (const Point p : lastResult.path) markOverlay(p, Overlay::Path);

    isAnimating = true;
    currentFrameIndex = 0;
}

void Visualizer::animateAlgorithm() {
    const int visitedCount = static_cast<int>(lastResult.visited.size());
    const int pathCount = static_cast<int>(lastResult.path.size());
    const int step = animationSpeed / 10 + 1;

    if (currentFrameIndex >= visitedCount + pathCount) {
        isAnimating = false;
        return;
    }

    if (currentFrameIndex < visitedCount) {
        if (currentFrameIndex % step == 0) {
            const int index = currentFrameIndex / step;
            if (index < visitedCount) {
                markOverlay(lastResult.visited[static_cast<std::size_t>(index)], Overlay::Visited);
            }
        }
    }
    else {
        const int pathIndex = (currentFrameIndex - visitedCount) / step;
        if (pathIndex < pathCount) {
            markOverlay(lastResult.path[static_cast<std::size_t>(pathIndex)], Overlay::Path);
        }
    }

    currentFrameIndex++;
}

void Visualizer::resetVisualization() {
    std::fill(overlay.begin(), overlay.end(), Overlay::None);
    lastResult = pathcore::SearchResult{};
    currentFrameIndex = 0;
    isAnimating = false;
}
