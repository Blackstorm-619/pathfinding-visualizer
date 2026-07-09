#include "Visualizer.h"
#include "Algorithms.h"
#include <iostream>
#include <sstream>
#include <optional>

Visualizer::Visualizer(Grid& grid, int windowWidth, int windowHeight)
    : grid(grid), windowWidth(windowWidth), windowHeight(windowHeight),
      isAnimating(false), animationSpeed(10), currentFrameIndex(0),
      currentAlgorithm(AlgorithmType::DIJKSTRA), pathFound(false),
      window(sf::VideoMode({static_cast<unsigned int>(windowWidth), static_cast<unsigned int>(windowHeight)}), "Pathfinding Visualizer") {

    colorEmpty = sf::Color::White;
    colorWall = sf::Color::Black;
    colorStart = sf::Color::Green;
    colorEnd = sf::Color::Red;
    colorVisited = sf::Color(173, 216, 230);
    colorPath = sf::Color::Yellow;
    colorGrid = sf::Color(200, 200, 200);

    window.setFramerateLimit(60);
}

Visualizer::~Visualizer() {
    if (window.isOpen()) {
        window.close();
    }
}

void Visualizer::run() {
    grid.setStart(5, 5);
    grid.setEnd(grid.getWidth() - 5, grid.getHeight() - 5);

    while (window.isOpen()) {
        handleInput();
        update();
        render();
    }
}

void Visualizer::handleInput() {
    while (const std::optional event = window.pollEvent()) {
        if (event->is<sf::Event::Closed>()) {
            window.close();
        }
        else if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>()) {
            int cellX = mousePressed->position.x / grid.getCellSize();
            int cellY = mousePressed->position.y / grid.getCellSize();

            if (grid.isValid(cellX, cellY)) {
                if (mousePressed->button == sf::Mouse::Button::Left) {
                    grid.toggleWall(cellX, cellY);
                }
                else if (mousePressed->button == sf::Mouse::Button::Right) {
                    grid.setStart(cellX, cellY);
                }
            }
        }
        else if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>()) {
            switch (keyPressed->code) {
                case sf::Keyboard::Key::D:
                    runAlgorithm(AlgorithmType::DIJKSTRA);
                    break;
                case sf::Keyboard::Key::A:
                    runAlgorithm(AlgorithmType::A_STAR);
                    break;
                case sf::Keyboard::Key::B:
                    runAlgorithm(AlgorithmType::BFS);
                    break;
                case sf::Keyboard::Key::F:
                    runAlgorithm(AlgorithmType::DFS);
                    break;
                case sf::Keyboard::Key::C:
                    resetVisualization();
                    break;
                case sf::Keyboard::Key::R:
                    grid.clearAll();
                    grid.setStart(5, 5);
                    grid.setEnd(grid.getWidth() - 5, grid.getHeight() - 5);
                    break;
                case sf::Keyboard::Key::Up:
                    animationSpeed = std::min(50, animationSpeed + 5);
                    break;
                case sf::Keyboard::Key::Down:
                    animationSpeed = std::max(1, animationSpeed - 5);
                    break;
                case sf::Keyboard::Key::L:
                    if (grid.loadMaze("mazes/maze1.txt")) {
                        std::cout << "Maze loaded from mazes/maze1.txt" << std::endl;
                        resetVisualization();
                    } else {
                        std::cout << "Failed to load maze (check dimensions match grid size)" << std::endl;
                    }
                    break;
                case sf::Keyboard::Key::S:
                    if (grid.saveMaze("mazes/maze1.txt")) {
                        std::cout << "Maze saved to mazes/maze1.txt" << std::endl;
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
    for (int y = 0; y < grid.getHeight(); ++y) {
        for (int x = 0; x < grid.getWidth(); ++x) {
            const Cell& cell = grid.getCell(x, y);
            drawCell(cell, window);
        }
    }
}

void Visualizer::drawCell(const Cell& cell, sf::RenderWindow& window) {
    sf::Color cellColor;

    switch (cell.type) {
        case CellType::EMPTY: cellColor = colorEmpty; break;
        case CellType::WALL: cellColor = colorWall; break;
        case CellType::START: cellColor = colorStart; break;
        case CellType::END: cellColor = colorEnd; break;
        case CellType::VISITED: cellColor = colorVisited; break;
        case CellType::PATH: cellColor = colorPath; break;
        default: cellColor = colorEmpty;
    }

    float size = static_cast<float>(grid.getCellSize() - 1);
    sf::RectangleShape rect(sf::Vector2f(size, size));
    rect.setPosition(sf::Vector2f(static_cast<float>(cell.x * grid.getCellSize()),
                                   static_cast<float>(cell.y * grid.getCellSize())));
    rect.setFillColor(cellColor);
    window.draw(rect);

    sf::RectangleShape border(sf::Vector2f(size, size));
    border.setPosition(sf::Vector2f(static_cast<float>(cell.x * grid.getCellSize()),
                                     static_cast<float>(cell.y * grid.getCellSize())));
    border.setFillColor(sf::Color::Transparent);
    border.setOutlineColor(colorGrid);
    border.setOutlineThickness(0.5f);
    window.draw(border);
}

void Visualizer::drawUI() {
    // Reserved for future text/HUD rendering
}

void Visualizer::runAlgorithm(AlgorithmType algo) {
    if (isAnimating) return;

    currentAlgorithm = algo;
    resetVisualization();

    switch (algo) {
        case AlgorithmType::DIJKSTRA:
            pathFound = Algorithms::dijkstra(grid, currentPath, currentVisited);
            break;
        case AlgorithmType::A_STAR:
            pathFound = Algorithms::aStar(grid, currentPath, currentVisited);
            break;
        case AlgorithmType::BFS:
            pathFound = Algorithms::bfs(grid, currentPath, currentVisited);
            break;
        case AlgorithmType::DFS:
            pathFound = Algorithms::dfs(grid, currentPath, currentVisited);
            break;
    }

    isAnimating = true;
    currentFrameIndex = 0;
}

void Visualizer::animateAlgorithm() {
    if (currentFrameIndex >= static_cast<int>(currentVisited.size() + currentPath.size())) {
        isAnimating = false;
        return;
    }

    if (currentFrameIndex < static_cast<int>(currentVisited.size())) {
        if (currentFrameIndex % (animationSpeed / 10 + 1) == 0) {
            int index = currentFrameIndex / (animationSpeed / 10 + 1);
            if (index < static_cast<int>(currentVisited.size())) {
                Cell* cell = currentVisited[index];
                if (cell->type != CellType::START && cell->type != CellType::END) {
                    cell->type = CellType::VISITED;
                }
            }
        }
    }
    else {
        int pathIndex = (currentFrameIndex - static_cast<int>(currentVisited.size())) / (animationSpeed / 10 + 1);
        if (pathIndex < static_cast<int>(currentPath.size())) {
            Cell* cell = currentPath[pathIndex];
            if (cell->type != CellType::START && cell->type != CellType::END) {
                cell->type = CellType::PATH;
            }
        }
    }

    currentFrameIndex++;
}

void Visualizer::resetVisualization() {
    grid.clearVisualization();
    currentVisited.clear();
    currentPath.clear();
    currentFrameIndex = 0;
    isAnimating = false;
    pathFound = false;
}