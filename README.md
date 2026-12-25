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

Requires CMake >= 3.24, Ninja and a C++17 compiler (GCC >= 9, Clang or MSVC).
SFML 3 is used from your system if installed; otherwise CMake downloads and
builds SFML 3.0.2 automatically on the first configure (needs git + network).

```bash
cmake --preset release
cmake --build --preset release
./build/release/PathfindingVisualizer
```

Presets: `debug`, `release`, and `ci` (release with warnings as errors).

**Windows:** use the MSYS2 UCRT64 toolchain. Install the tools once with
`pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja}` and make sure
`C:\msys64\ucrt64\bin` comes first on `PATH`; older MinGW installs (GCC 6.x) are
rejected at configure time. The resulting `.exe` is statically linked and runs
without extra DLLs.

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
