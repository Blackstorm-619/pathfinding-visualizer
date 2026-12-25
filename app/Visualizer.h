#ifndef VISUALIZER_H
#define VISUALIZER_H

/// @file Visualizer.h
/// @brief SFML desktop front end for pathcore: draws the grid, handles input,
///        and replays search results.

#include "pathcore/Grid.h"
#include "pathcore/Search.h"

#include <SFML/Graphics.hpp>

#include <cstdint>
#include <vector>

class Visualizer {
public:
    /// @param grid      Grid to display and edit; must outlive the Visualizer.
    /// @param cellSize  Side length of one cell, in pixels.
    Visualizer(pathcore::Grid& grid, int cellSize, int windowWidth, int windowHeight);

    /// @brief Run the event/update/render loop until the window is closed.
    void run();

private:
    /// Per-cell search overlay drawn on top of the terrain.
    enum class Overlay : std::uint8_t { None, Visited, Path };

    void handleInput();
    void update();
    void render();
    void drawGrid();
    void drawCell(pathcore::Point p, sf::RenderWindow& target);
    void drawUI();

    void runAlgorithm(pathcore::Algorithm algorithm);
    void animateAlgorithm();
    void resetVisualization();
    void placeDefaultMarkers();
    void markOverlay(pathcore::Point p, Overlay value);

    pathcore::Grid& grid;
    int cellSize;
    sf::RenderWindow window;

    // Colors
    sf::Color colorEmpty;
    sf::Color colorWall;
    sf::Color colorStart;
    sf::Color colorEnd;
    sf::Color colorVisited;
    sf::Color colorPath;
    sf::Color colorGrid;

    // Search overlay and animation state
    std::vector<Overlay> overlay;  ///< One entry per cell, row-major (Grid::index).
    pathcore::SearchResult lastResult;
    bool isAnimating;
    int animationSpeed;
    int currentFrameIndex;
};

#endif
