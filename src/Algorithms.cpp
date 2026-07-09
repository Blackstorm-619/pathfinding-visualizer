#include "Algorithms.h"
#include <queue>
#include <cmath>
#include <set>
#include <algorithm>

struct CompareCell {
    bool operator()(Cell* a, Cell* b) const {
        return a->fCost > b->fCost;
    }
};

struct CompareDijkstra {
    bool operator()(Cell* a, Cell* b) const {
        return a->gCost > b->gCost;
    }
};

bool Algorithms::dijkstra(Grid& grid, std::vector<Cell*>& path, std::vector<Cell*>& visited) {
    grid.clearVisualization();
    path.clear();
    visited.clear();
    
    auto start = grid.getStartPos();
    auto end = grid.getEndPos();
    
    if (start.first == -1 || end.first == -1) return false;
    
    Cell& startCell = grid.getCell(start.first, start.second);
    Cell& endCell = grid.getCell(end.first, end.second);
    
    startCell.gCost = 0;
    
    std::priority_queue<Cell*, std::vector<Cell*>, CompareDijkstra> openSet;
    std::set<Cell*> closedSet;
    
    openSet.push(&startCell);
    
    while (!openSet.empty()) {
        Cell* current = openSet.top();
        openSet.pop();
        
        if (closedSet.count(current)) continue;
        
        closedSet.insert(current);
        visited.push_back(current);
        
        if (current->type != CellType::START && current->type != CellType::END) {
            current->type = CellType::VISITED;
        }
        
        if (current == &endCell) {
            reconstructPath(&endCell, path);
            return true;
        }
        
        auto neighbors = grid.getNeighbors(*current);
        for (Cell* neighbor : neighbors) {
            if (closedSet.count(neighbor)) continue;
            
            float newGCost = current->gCost + 1.0f;
            
            if (neighbor->gCost == 0 && neighbor != &startCell) {
                neighbor->gCost = newGCost;
                neighbor->parent = current;
                openSet.push(neighbor);
            } else if (newGCost < neighbor->gCost) {
                neighbor->gCost = newGCost;
                neighbor->parent = current;
                openSet.push(neighbor);
            }
        }
    }
    
    return false;
}

bool Algorithms::aStar(Grid& grid, std::vector<Cell*>& path, std::vector<Cell*>& visited) {
    grid.clearVisualization();
    path.clear();
    visited.clear();
    
    auto start = grid.getStartPos();
    auto end = grid.getEndPos();
    
    if (start.first == -1 || end.first == -1) return false;
    
    Cell& startCell = grid.getCell(start.first, start.second);
    Cell& endCell = grid.getCell(end.first, end.second);
    
    startCell.gCost = 0;
    startCell.hCost = grid.heuristic(startCell.x, startCell.y, endCell.x, endCell.y);
    startCell.fCost = startCell.gCost + startCell.hCost;
    
    std::priority_queue<Cell*, std::vector<Cell*>, CompareCell> openSet;
    std::set<Cell*> closedSet;
    
    openSet.push(&startCell);
    
    while (!openSet.empty()) {
        Cell* current = openSet.top();
        openSet.pop();
        
        if (closedSet.count(current)) continue;
        
        closedSet.insert(current);
        visited.push_back(current);
        
        if (current->type != CellType::START && current->type != CellType::END) {
            current->type = CellType::VISITED;
        }
        
        if (current == &endCell) {
            reconstructPath(&endCell, path);
            return true;
        }
        
        auto neighbors = grid.getNeighbors(*current);
        for (Cell* neighbor : neighbors) {
            if (closedSet.count(neighbor)) continue;
            
            float newGCost = current->gCost + 1.0f;
            
            if (neighbor->gCost == 0 && neighbor != &startCell) {
                neighbor->gCost = newGCost;
                neighbor->hCost = grid.heuristic(neighbor->x, neighbor->y, endCell.x, endCell.y);
                neighbor->fCost = neighbor->gCost + neighbor->hCost;
                neighbor->parent = current;
                openSet.push(neighbor);
            } else if (newGCost < neighbor->gCost) {
                neighbor->gCost = newGCost;
                neighbor->hCost = grid.heuristic(neighbor->x, neighbor->y, endCell.x, endCell.y);
                neighbor->fCost = neighbor->gCost + neighbor->hCost;
                neighbor->parent = current;
                openSet.push(neighbor);
            }
        }
    }
    
    return false;
}

bool Algorithms::bfs(Grid& grid, std::vector<Cell*>& path, std::vector<Cell*>& visited) {
    grid.clearVisualization();
    path.clear();
    visited.clear();
    
    auto start = grid.getStartPos();
    auto end = grid.getEndPos();
    
    if (start.first == -1 || end.first == -1) return false;
    
    Cell& startCell = grid.getCell(start.first, start.second);
    Cell& endCell = grid.getCell(end.first, end.second);
    
    std::queue<Cell*> queue;
    std::set<Cell*> visitedSet;
    
    queue.push(&startCell);
    startCell.distance = 0;
    visitedSet.insert(&startCell);
    
    while (!queue.empty()) {
        Cell* current = queue.front();
        queue.pop();
        
        visited.push_back(current);
        
        if (current->type != CellType::START && current->type != CellType::END) {
            current->type = CellType::VISITED;
        }
        
        if (current == &endCell) {
            reconstructPath(&endCell, path);
            return true;
        }
        
        auto neighbors = grid.getNeighbors(*current);
        for (Cell* neighbor : neighbors) {
            if (!visitedSet.count(neighbor)) {
                neighbor->distance = current->distance + 1;
                neighbor->parent = current;
                visitedSet.insert(neighbor);
                queue.push(neighbor);
            }
        }
    }
    
    return false;
}

bool Algorithms::dfs(Grid& grid, std::vector<Cell*>& path, std::vector<Cell*>& visited) {
    grid.clearVisualization();
    path.clear();
    visited.clear();
    
    auto start = grid.getStartPos();
    auto end = grid.getEndPos();
    
    if (start.first == -1 || end.first == -1) return false;
    
    Cell& startCell = grid.getCell(start.first, start.second);
    Cell& endCell = grid.getCell(end.first, end.second);
    
    std::set<Cell*> visitedSet;
    std::vector<Cell*> stack;
    
    stack.push_back(&startCell);
    startCell.parent = nullptr;
    
    while (!stack.empty()) {
        Cell* current = stack.back();
        stack.pop_back();
        
        if (visitedSet.count(current)) continue;
        
        visitedSet.insert(current);
        visited.push_back(current);
        
        if (current->type != CellType::START && current->type != CellType::END) {
            current->type = CellType::VISITED;
        }
        
        if (current == &endCell) {
            reconstructPath(&endCell, path);
            return true;
        }
        
        auto neighbors = grid.getNeighbors(*current);
        for (Cell* neighbor : neighbors) {
            if (!visitedSet.count(neighbor)) {
                if (neighbor->parent == nullptr && neighbor != &startCell) {
                    neighbor->parent = current;
                }
                stack.push_back(neighbor);
            }
        }
    }
    
    return false;
}

void Algorithms::reconstructPath(Cell* endCell, std::vector<Cell*>& path) {
    Cell* current = endCell;
    while (current != nullptr) {
        path.push_back(current);
        if (current->type != CellType::START && current->type != CellType::END) {
            current->type = CellType::PATH;
        }
        current = current->parent;
    }
    std::reverse(path.begin(), path.end());
}