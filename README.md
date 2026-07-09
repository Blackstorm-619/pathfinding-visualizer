# Pathfinding Algorithm Visualizer

An interactive C++ application built with SFML that visualizes pathfinding algorithms on a resizable 2D grid.

## Features

- 4 algorithms: Dijkstra's, A*, BFS, DFS
- Interactive wall placement via mouse click
- Real-time visualization of the search process and final path
- Maze save/load from file
- Adjustable grid size via command-line arguments
- Adjustable animation speed

## Build Instructions

Requires CMake and SFML 3.0 (via vcpkg).

```bash
mkdir build && cd build
cmake -DCMAKE_TOOLCHAIN_FILE=<path-to-vcpkg>/scripts/buildsystems/vcpkg.cmake ..
cmake --build . --config Release
```

## Usage

```bash
PathfindingVisualizer.exe [width] [height]
```

### Controls

| Input | Action |
|---|---|
| Left Click | Toggle wall |
| Right Click | Set start position |
| D | Run Dijkstra's |
| A | Run A* |
| B | Run BFS |
| F | Run DFS |
| C | Clear visualization (keep walls) |
| R | Reset grid |
| L | Load maze from mazes/maze1.txt |
| S | Save maze to mazes/maze1.txt |
| Up/Down | Adjust animation speed |
