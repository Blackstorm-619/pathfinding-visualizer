#include "Grid.h"
#include <fstream>
#include <cmath>
#include <iostream>

Grid::Grid(int gridWidth, int gridHeight, int cellSizePx)
    : width(gridWidth), height(gridHeight), cellSize(cellSizePx),
      startPos(-1, -1), endPos(-1, -1) {
    grid.resize(height, std::vector<Cell>(width));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            grid[y][x] = Cell(x, y, CellType::EMPTY);
        }
    }
}

Grid::~Grid() {}

Cell& Grid::getCell(int x, int y) {
    if (!isValid(x, y)) {
        throw std::out_of_range("Cell out of bounds");
    }
    return grid[y][x];
}

const Cell& Grid::getCell(int x, int y) const {
    if (!isValid(x, y)) {
        throw std::out_of_range("Cell out of bounds");
    }
    return grid[y][x];
}

void Grid::toggleWall(int x, int y) {
    if (!isValid(x, y)) return;
    
    Cell& cell = grid[y][x];
    if (cell.type == CellType::WALL) {
        cell.type = CellType::EMPTY;
    } else if (cell.type == CellType::EMPTY) {
        cell.type = CellType::WALL;
    }
}

void Grid::setStart(int x, int y) {
    if (!isValid(x, y)) return;
    
    if (startPos.first != -1 && startPos.second != -1) {
        if (grid[startPos.second][startPos.first].type == CellType::START) {
            grid[startPos.second][startPos.first].type = CellType::EMPTY;
        }
    }
    
    startPos = {x, y};
    grid[y][x].type = CellType::START;
}

void Grid::setEnd(int x, int y) {
    if (!isValid(x, y)) return;
    
    if (endPos.first != -1 && endPos.second != -1) {
        if (grid[endPos.second][endPos.first].type == CellType::END) {
            grid[endPos.second][endPos.first].type = CellType::EMPTY;
        }
    }
    
    endPos = {x, y};
    grid[y][x].type = CellType::END;
}

void Grid::clearVisualization() {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (grid[y][x].type == CellType::VISITED || grid[y][x].type == CellType::PATH) {
                grid[y][x].type = CellType::EMPTY;
            }
            grid[y][x].parent = nullptr;
            grid[y][x].distance = -1;
            grid[y][x].gCost = 0;
            grid[y][x].hCost = 0;
            grid[y][x].fCost = 0;
        }
    }
}

void Grid::clearAll() {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            grid[y][x].type = CellType::EMPTY;
            grid[y][x].parent = nullptr;
            grid[y][x].distance = -1;
            grid[y][x].gCost = 0;
            grid[y][x].hCost = 0;
            grid[y][x].fCost = 0;
        }
    }
    startPos = {-1, -1};
    endPos = {-1, -1};
}

bool Grid::isValid(int x, int y) const {
    return x >= 0 && x < width && y >= 0 && y < height;
}

bool Grid::isWalkable(int x, int y) const {
    if (!isValid(x, y)) return false;
    CellType type = grid[y][x].type;
    return type != CellType::WALL;
}

std::vector<Cell*> Grid::getNeighbors(Cell& cell) {
    return getNeighbors(cell.x, cell.y);
}

std::vector<Cell*> Grid::getNeighbors(int x, int y) {
    std::vector<Cell*> neighbors;
    
    int dx[] = {0, 0, -1, 1};
    int dy[] = {-1, 1, 0, 0};
    
    for (int i = 0; i < 4; ++i) {
        int nx = x + dx[i];
        int ny = y + dy[i];
        
        if (isValid(nx, ny) && isWalkable(nx, ny)) {
            neighbors.push_back(&grid[ny][nx]);
        }
    }
    
    return neighbors;
}

bool Grid::loadMaze(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Could not open file: " << filename << std::endl;
        return false;
    }
    
    int w, h;
    file >> w >> h;
    
    if (w != width || h != height) {
        std::cerr << "Maze dimensions do not match grid dimensions" << std::endl;
        return false;
    }
    
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int type;
            file >> type;
            grid[y][x].type = static_cast<CellType>(type);
            
            if (grid[y][x].type == CellType::START) {
                startPos = {x, y};
            } else if (grid[y][x].type == CellType::END) {
                endPos = {x, y};
            }
        }
    }
    
    file.close();
    return true;
}

bool Grid::saveMaze(const std::string& filename) const {
    std::ofstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Could not open file: " << filename << std::endl;
        return false;
    }
    
    file << width << " " << height << "\n";
    
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            file << static_cast<int>(grid[y][x].type) << " ";
        }
        file << "\n";
    }
    
    file.close();
    return true;
}

float Grid::heuristic(int x1, int y1, int x2, int y2) const {
    float dx = static_cast<float>(x2 - x1);
    float dy = static_cast<float>(y2 - y1);
    return std::sqrt(dx * dx + dy * dy);
}