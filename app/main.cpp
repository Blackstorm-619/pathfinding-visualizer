#include <iostream>
#include <cstdlib>
#include "Visualizer.h"
#include "pathcore/Grid.h"

int main(int argc, char* argv[]) {
    try {
        int gridWidth = 100;
        int gridHeight = 80;
        int cellSize = 10;

        // Optional CLI args: PathfindingVisualizer.exe <width> <height>
        if (argc >= 3) {
            gridWidth = std::atoi(argv[1]);
            gridHeight = std::atoi(argv[2]);

            if (gridWidth <= 0 || gridHeight <= 0) {
                std::cerr << "Invalid grid size. Using defaults (100x80)." << std::endl;
                gridWidth = 100;
                gridHeight = 80;
            }
        }

        int windowWidth = gridWidth * cellSize;
        int windowHeight = gridHeight * cellSize;

        pathcore::Grid grid(gridWidth, gridHeight);
        Visualizer visualizer(grid, cellSize, windowWidth, windowHeight);

        std::cout << "=== Pathfinding Visualizer ===" << std::endl;
        std::cout << "Grid size: " << gridWidth << "x" << gridHeight << std::endl;
        std::cout << "\nControls:" << std::endl;
        std::cout << "  Left Click   - Toggle Wall" << std::endl;
        std::cout << "  Right Click  - Set Start Position" << std::endl;
        std::cout << "  D Key        - Run Dijkstra's Algorithm" << std::endl;
        std::cout << "  A Key        - Run A* Algorithm" << std::endl;
        std::cout << "  B Key        - Run BFS Algorithm" << std::endl;
        std::cout << "  F Key        - Run DFS Algorithm" << std::endl;
        std::cout << "  C Key        - Clear Visualization (Keep Walls)" << std::endl;
        std::cout << "  R Key        - Reset Grid (Clear Everything)" << std::endl;
        std::cout << "  L Key        - Load Maze from mazes/maze1.txt" << std::endl;
        std::cout << "  S Key        - Save Maze to mazes/maze1.txt" << std::endl;
        std::cout << "  Up/Down Keys - Adjust Animation Speed" << std::endl;
        std::cout << "\nUsage: PathfindingVisualizer.exe [width] [height]" << std::endl;
        std::cout << "Starting visualization..." << std::endl;

        visualizer.run();

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}