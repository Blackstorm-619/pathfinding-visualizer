#ifndef GRID_H
#define GRID_H

#include <vector>
#include <utility>
#include <string>

enum class CellType {
    EMPTY = 0,
    WALL = 1,
    START = 2,
    END = 3,
    PATH = 4,
    VISITED = 5
};

struct Cell {
    int x, y;
    CellType type;
    float gCost;
    float hCost;
    float fCost;
    int distance;
    Cell* parent;

    Cell(int cx = 0, int cy = 0, CellType cellType = CellType::EMPTY)
        : x(cx), y(cy), type(cellType), gCost(0), hCost(0), fCost(0), 
          distance(-1), parent(nullptr) {}
};

class Grid {
private:
    std::vector<std::vector<Cell>> grid;
    int width, height;
    int cellSize;
    std::pair<int, int> startPos;
    std::pair<int, int> endPos;

public:
    Grid(int width, int height, int cellSize = 10);
    ~Grid();

    int getWidth() const { return width; }
    int getHeight() const { return height; }
    int getCellSize() const { return cellSize; }
    Cell& getCell(int x, int y);
    const Cell& getCell(int x, int y) const;
    std::pair<int, int> getStartPos() const { return startPos; }
    std::pair<int, int> getEndPos() const { return endPos; }

    void toggleWall(int x, int y);
    void setStart(int x, int y);
    void setEnd(int x, int y);
    void clearVisualization();
    void clearAll();
    bool isValid(int x, int y) const;
    bool isWalkable(int x, int y) const;

    std::vector<Cell*> getNeighbors(Cell& cell);
    std::vector<Cell*> getNeighbors(int x, int y);

    bool loadMaze(const std::string& filename);
    bool saveMaze(const std::string& filename) const;

    float heuristic(int x1, int y1, int x2, int y2) const;
};

#endif