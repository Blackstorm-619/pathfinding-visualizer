#ifndef VISUALIZER_H
#define VISUALIZER_H

/// @file Visualizer.h
/// @brief SFML desktop front end for pathcore: draws the grid, handles input,
///        and replays search results step by step.

#include "pathcore/Grid.h"
#include "pathcore/Search.h"

#include <SFML/Graphics.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class Visualizer {
public:
    /// @param grid      Grid to display and edit; must outlive the Visualizer.
    /// @param cellSize  Side length of one cell, in pixels (>= 1).
    /// @param mazePath  File used by the Load (L) and Save (S) keys.
    Visualizer(pathcore::Grid& grid, int cellSize, std::string mazePath);

    /// @brief Run the event/update/render loop until the window is closed.
    void run();

    /// @brief Default start marker for a grid: 5 cells in from the top-left
    ///        corner, pulled closer on small grids. Always differs from defaultEnd().
    [[nodiscard]] static pathcore::Point defaultStart(const pathcore::Grid& grid) noexcept;
    /// @brief Default end marker: mirrors defaultStart() near the bottom-right corner.
    [[nodiscard]] static pathcore::Point defaultEnd(const pathcore::Grid& grid) noexcept;

    /// @brief Number of replay speed levels (Up/Down keys move between 1 and this).
    static constexpr int kSpeedLevels = 10;

private:
    /// Per-cell search overlay drawn on top of the terrain.
    enum class Overlay : std::uint8_t { None, Visited, Path };

    void handleEvent(const sf::Event& event);
    void handleMouse(const sf::Event::MouseButtonPressed& mouse);
    void handleKey(sf::Keyboard::Key key);
    void update();
    void render();

    void runAlgorithm(pathcore::Algorithm algorithm);
    void resetVisualization();
    void placeDefaultMarkers();
    void loadMaze();
    void saveMaze();
    void updateTitle();

    void buildGeometry();
    [[nodiscard]] sf::Color colorFor(pathcore::Point p, std::size_t index) const;
    [[nodiscard]] std::size_t visitedPerFrame() const noexcept;
    [[nodiscard]] std::size_t pathPerFrame() const noexcept;

    pathcore::Grid& grid;
    int cellSize;
    std::string mazePath;
    sf::RenderWindow window;
    sf::VertexArray cells;  ///< Two triangles per cell; positions fixed, colors updated per frame.

    // Search overlay and replay state
    std::vector<Overlay> overlay;  ///< One entry per cell, row-major (Grid::index).
    std::optional<pathcore::Algorithm> lastAlgorithm;
    pathcore::SearchResult lastResult;
    std::size_t revealedVisited = 0;
    std::size_t revealedPath = 0;
    bool isAnimating = false;
    int speedLevel = 5;
};

#endif
