#ifndef ALGORITHMS_H
#define ALGORITHMS_H

#include "Grid.h"
#include <vector>
#include <queue>

class Algorithms {
public:
    // Dijkstra's Algorithm
    static bool dijkstra(Grid& grid, std::vector<Cell*>& path, std::vector<Cell*>& visited);
    
    // A* Algorithm
    static bool aStar(Grid& grid, std::vector<Cell*>& path, std::vector<Cell*>& visited);
    
    // Breadth-First Search
    static bool bfs(Grid& grid, std::vector<Cell*>& path, std::vector<Cell*>& visited);
    
    // Depth-First Search
    static bool dfs(Grid& grid, std::vector<Cell*>& path, std::vector<Cell*>& visited);
    
private:
    // Helper to reconstruct path from parent pointers
    static void reconstructPath(Cell* endCell, std::vector<Cell*>& path);
};

#endif