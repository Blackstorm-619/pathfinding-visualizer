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
ctest --preset release            # unit tests (pathcore only, no SFML)
./build/release/PathfindingVisualizer
```

Presets: `debug`, `release`, and `ci` (release with warnings as errors).
Options: `-DPF_BUILD_DESKTOP=OFF` builds only the core library and tests
(no SFML download); `-DPF_BUILD_TESTS=OFF` skips the tests (and doctest).

**Windows:** use the MSYS2 UCRT64 toolchain. Install the tools once with
`pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja}` and make sure
`C:\msys64\ucrt64\bin` comes first on `PATH`; older MinGW installs (GCC 6.x) are
rejected at configure time. The resulting `.exe` is statically linked and runs
without extra DLLs.

## Usage

```bash
PathfindingVisualizer [width height] [--maze PATH]
```

- `width`, `height`: grid size in cells, 2-500 (default 100 x 80). The window
  is scaled to fit the screen.
- `--maze PATH`: file used by the L / S keys. Defaults to `./mazes/maze1.txt`
  when run from the repo root, otherwise the repo's copy.

Invalid arguments print the usage and exit with code 2.

### Controls

| Input | Action |
|---|---|
| Left Click | Toggle wall |
| Right Click | Set start |
| Shift + Right Click / Middle Click | Set end |
| D / A / B / F | Run Dijkstra / A* / BFS / DFS |
| C | Clear search results (keep walls) |
| R | Reset grid |
| L / S | Load / save the maze file |
| Up / Down | Faster / slower replay (10 levels) |

Search stats (cells visited, path length, time) are shown in the window title.
Editing the grid clears the previous result.

### Maze file format

`width height` on the first line, then `height` rows of `width` integers:
`0` empty, `1` wall, `2` start, `3` end (at most one each). Values `4`/`5`
from older versions load as empty. Malformed files are rejected with a
message naming the offending cell.

## API server (pathd)

`pathd` serves the pathfinding core as a JSON HTTP API for the web frontend.

```bash
./build/release/server/pathd            # http://127.0.0.1:8080
./build/release/server/pathd --help     # --host, --port, --mazes-dir, --cors-origin, --quiet
```

| Method | Path | Body / result |
|---|---|---|
| GET | `/api/health` | `{status, service, version}` |
| GET | `/api/algorithms` | `[{id, name, optimal, description}]` |
| POST | `/api/solve` | Grid + `algorithm` -> `{algorithm, found, visited, path, stats}` |
| POST | `/api/compare` | Grid -> `{results: [...]}` for all four algorithms |
| GET | `/api/mazes` | `{mazes: [{name, width, height}]}` |
| GET | `/api/mazes/{name}` | Grid |
| POST | `/api/maze/generate` | `{width, height, seed?, loops?}` -> Grid + `{seed, loops}` |

A Grid is `{width, height, walls: [[x,y],...], start: [x,y], end: [x,y]}`
(2-200 cells per side). POST bodies must be `application/json` (max 2 MB).
Errors return `{"error": "..."}` with status 400, 404, 413 or 415. By default
the server only listens on 127.0.0.1 and allows CORS from the Vite dev server
(`http://localhost:5173`).

## Web frontend (`web/`)

A Vite + React + TypeScript single page that drives `pathd`: a `<canvas>` grid
with `requestAnimationFrame` replay, no UI or state libraries.

```bash
./build/release/server/pathd             # terminal 1: API on 127.0.0.1:8080
cd web && npm install && npm run dev     # terminal 2: http://localhost:5173
```

The dev (and `npm run preview`) server proxies `/api` to `pathd`. If port 8080
is taken, start `pathd --port 8090` and run `PATHD_URL=http://127.0.0.1:8090 npm run dev`.
To skip the proxy, set `VITE_API_URL` (see `web/.env.example`).
`npm run build` type-checks with `tsc` and writes `web/dist/`.

- **Toolbar:** algorithm picker, Run, Clear, Reset walls, maze size and `loops`
  for Generate maze, preset mazes from `/api/mazes`, replay speed, and draw
  mode (walls / start / end).
- **Canvas:** drag to paint or erase walls; drag the green start and pink end
  markers. After a run, edits re-solve live.
- **Stats strip:** visited cells, path length, server search time, round trip.
- **Compare view:** all four algorithms solve the current maze in one
  `/api/compare` call and replay side by side at the same speed, with
  "fewest visited" / "shortest path" badges, live counters and a bar chart of
  cells visited and path length (separate scales). The maze is shared with the
  Visualizer, and both views keep their state when you switch tabs.
- **Shortcuts:** <kbd>Space</kbd> run (or race in Compare), <kbd>G</kbd> generate,
  <kbd>C</kbd> clear, <kbd>1</kbd>/<kbd>2</kbd> switch Visualizer/Compare.

## Smoke test and CI

`scripts/smoke.mjs` (Node 22+, no dependencies) is an end-to-end check of a
built `pathd` plus the web build:

```bash
node scripts/smoke.mjs                       # finds build/{ci,release,debug}/server/pathd
node scripts/smoke.mjs --pathd path/to/pathd --port 8090 --skip-web
```

It starts `pathd` on a free OS-assigned port (or `--port` / `PATHD_PORT`),
checks `/api/health`, `/api/algorithms`, `/api/solve`, `/api/compare` (pinned
results on `mazes/maze1`), `/api/maze/generate` and the 400/404/415 error
paths, stops `pathd` with SIGTERM (it must exit 0 and print `pathd stopped.`;
Windows has no SIGTERM, so there it is force-stopped), then runs
`npm run build` in `web/` and fails on any warning. Exit code 0 means everything
passed.

GitHub Actions (`.github/workflows/ci.yml`) runs three parallel jobs on Ubuntu
24.04:

| Job | What it does |
|-----|--------------|
| `core-server` | `ci` preset with `-DPF_BUILD_DESKTOP=OFF` (no SFML), `ctest`, then the API smoke test |
| `web` | `npm ci` and `npm run build` (type-check + Vite) |
| `desktop` | builds the SFML app only; `build/_deps` and ccache are cached so it stays off the critical path |
