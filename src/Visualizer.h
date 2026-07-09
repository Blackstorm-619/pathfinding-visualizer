#ifndef VISUALIZER_H
#define VISUALIZER_H

#include "Grid.h"
#include <SFML/Graphics.hpp>
#include <vector>

enum class AlgorithmType {
    DIJKSTRA,
    A_STAR,
    BFS,
    DFS
};

class Visualizer {
private:
    Grid& grid;
    sf::RenderWindow window;
    int windowWidth, windowHeight;
    
    // Colors
    sf::Color colorEmpty;
    sf::Color colorWall;
    sf::Color colorStart;
    sf::Color colorEnd;
    sf::Color colorVisited;
    sf::Color colorPath;
    sf::Color colorGrid;
    
    // Animation
    bool isAnimating;
    int animationSpeed;
    int currentFrameIndex;
    std::vector<Cell*> currentVisited;
    std::vector<Cell*> currentPath;
    
    // Algorithm state
    AlgorithmType currentAlgorithm;
    bool pathFound;

public:
    Visualizer(Grid& grid, int windowWidth = 1000, int windowHeight = 800);
    ~Visualizer();
    
    void run();
    
private:
    void handleInput();
    void update();
    void render();
    void drawGrid();
    void drawCell(const Cell& cell, sf::RenderWindow& window);
    void drawUI();
    
    void runAlgorithm(AlgorithmType algo);
    void animateAlgorithm();
    void resetVisualization();
};

#endif