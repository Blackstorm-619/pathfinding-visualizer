# Pathfinding Visualizer

[![CI](https://github.com/Blackstorm-619/pathfinding-visualizer/actions/workflows/ci.yml/badge.svg)](https://github.com/Blackstorm-619/pathfinding-visualizer/actions/workflows/ci.yml)

Dijkstra, A\*, BFS and DFS on an editable grid, written in C++17. One SFML-free
core library (`pathcore`) is shared by a native SFML desktop app and a small
JSON HTTP server (`pathd`) that powers a Vite + React web frontend with
animated replays and a side-by-side algorithm race.

<!-- DEMO: drop the demo recording in docs/media/ and uncomment ONE of these.
<p align="center">
  <img src="docs/media/demo.gif" alt="Drawing walls, running A*, then racing all four algorithms in the Compare view" width="900">
</p>

Or, for an MP4 uploaded through the GitHub web editor (paste the user-attachments URL):
https://github.com/user-attachments/assets/REPLACE-ME
-->

## Highlights

- **Four algorithms, one core:** Dijkstra, A\* (Manhattan heuristic), BFS and
  DFS behind a single `pathcore::solve(grid, algorithm)` call, returning the
  visit order, the path and timing.
- **Web visualizer:** paint walls, drag start/end markers, generate seeded
  mazes, and watch the search replay on a `<canvas>`. Edits re-solve live.
- **Compare view:** all four algorithms solve the same maze in one request and
  replay side by side, with a bar chart of cells visited and path length.
- **Desktop app:** the same algorithms in a native SFML 3 window, with maze
  files you can load and save.
- **Tested:** 47 doctest cases run through `ctest`, an end-to-end smoke script
  for the API and the web build, and GitHub Actions CI with warnings treated as
  errors.

<!-- SCREENSHOTS: save the captures in docs/media/ (see docs/media/README.md
     for names and sizes) and uncomment this section.
## Screenshots

| Visualizer | Compare |
|---|---|
| ![Visualizer: A* path through a generated maze](docs/media/visualizer.png) | ![Compare: four algorithms racing on the same maze](docs/media/compare.png) |

![Desktop app (SFML)](docs/media/desktop.png)
-->

## Contents

- [Quickstart: web (pathd + web/)](#quickstart-web-pathd--web)
- [Quickstart: desktop app](#quickstart-desktop-app)
- [Architecture](#architecture)
- [API reference](#api-reference)
- [Testing](#testing)
- [Project layout](#project-layout)

## Prerequisites

| For | You need |
|---|---|
| C++ (all targets) | CMake 3.24+, Ninja, a C++17 compiler (GCC 9+, Clang or MSVC), git + network on the first configure |
| Web frontend and smoke test | Node.js 22+ and npm |
| Desktop app on Linux | X11/GL dev packages for SFML: `libx11-dev libxrandr-dev libxcursor-dev libxi-dev libudev-dev libgl1-mesa-dev libegl1-mesa-dev libfreetype-dev` |

The first configure downloads the C++ dependencies with CMake FetchContent
(SFML 3.0.2 unless already installed, cpp-httplib 0.20.0, nlohmann/json
3.12.0, doctest 2.4.12) into `build/_deps`.

**Windows:** use the MSYS2 UCRT64 toolchain. Install it once with
`pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja}` and put
`C:\msys64\ucrt64\bin` first on `PATH`. Older MinGW installs (GCC 6.x) are
rejected at configure time. Executables are statically linked and need no
extra DLLs.

## Quickstart: web (pathd + web/)

```bash
# 1. Build the server (skip the SFML desktop app for a faster first build)
cmake --preset release -DPF_BUILD_DESKTOP=OFF
cmake --build --preset release

# 2. Terminal 1: start the API on http://127.0.0.1:8080
./build/release/server/pathd

# 3. Terminal 2: start the frontend on http://localhost:5173
cd web
npm install
npm run dev
```

The Vite dev server (and `npm run preview`) proxies `/api` to `pathd`. If port
8080 is busy, run `pathd --port 8090` and start the frontend with
`PATHD_URL=http://127.0.0.1:8090 npm run dev`. To call `pathd` directly instead
of through the proxy, set `VITE_API_URL` (see `web/.env.example`).
`npm run build` type-checks with `tsc` and writes a static bundle to
`web/dist/`.

### Using the web app

- **Toolbar:** algorithm picker, Run, Clear, Reset walls, maze size and `loops`
  (how many extra openings) for Generate maze, preset mazes from `/api/mazes`,
  replay speed, and draw mode (walls / start / end).
- **Canvas:** drag to paint or erase walls, and drag the green start and pink
  end markers. After a run, every edit re-solves live.
- **Stats strip:** cells visited, path length, server search time and round
  trip.
- **Compare view:** all four algorithms replay side by side at the same speed,
  with "Fewest visited" and "Shortest path" badges, live counters and a bar
  chart (cells visited and path length on separate scales). The maze is shared
  with the Visualizer, and both views keep their state when you switch tabs.

| Key | Action |
|---|---|
| <kbd>Space</kbd> / <kbd>Enter</kbd> | Run (race all four in Compare) |
| <kbd>G</kbd> | Generate a maze |
| <kbd>C</kbd> | Clear results |
| <kbd>1</kbd> / <kbd>2</kbd> | Switch to Visualizer / Compare |

### pathd options

```text
pathd [--host HOST] [--port PORT] [--mazes-dir DIR] [--cors-origin ORIGIN]... [--quiet]
  --host HOST           Interface to bind (default 127.0.0.1; use 0.0.0.0 to expose)
  --port PORT           TCP port, 0-65535 (default 8080; 0 picks a free port)
  --mazes-dir DIR       Directory of *.txt mazes for /api/mazes
                        (default ./mazes if present, else the repo copy)
  --cors-origin ORIGIN  Allowed browser origin; repeatable, '*' allows any
                        (default http://localhost:5173 and http://127.0.0.1:5173)
  --quiet               Don't log requests
```

A port that is already in use is a startup error, not a silent second
listener. `Ctrl+C` (or SIGTERM) stops the server cleanly.

## Quickstart: desktop app

```bash
cmake --preset release
cmake --build --preset release
./build/release/PathfindingVisualizer              # 100 x 80 grid
./build/release/PathfindingVisualizer 60 40 --maze mazes/maze1.txt
```

```text
PathfindingVisualizer [width height] [--maze PATH]
```

- `width`, `height`: grid size in cells, 2-500 (default 100 x 80). The window
  is scaled to fit the screen.
- `--maze PATH`: file used by the L / S keys. Defaults to `./mazes/maze1.txt`
  when run from the repo root, otherwise the repo's copy.

Invalid arguments print the usage and exit with code 2.

| Input | Action |
|---|---|
| Left click | Toggle wall |
| Right click | Set start |
| Shift + right click / middle click | Set end |
| <kbd>D</kbd> / <kbd>A</kbd> / <kbd>B</kbd> / <kbd>F</kbd> | Run Dijkstra / A\* / BFS / DFS |
| <kbd>C</kbd> | Clear search results (keep walls) |
| <kbd>R</kbd> | Reset grid |
| <kbd>L</kbd> / <kbd>S</kbd> | Load / save the maze file |
| <kbd>Up</kbd> / <kbd>Down</kbd> | Faster / slower replay (10 levels) |

Search stats (cells visited, path length, time) appear in the window title.
Editing the grid clears the previous result.

### Maze file format

`width height` on the first line, then `height` rows of `width` integers:
`0` empty, `1` wall, `2` start, `3` end (at most one each). Values `4` and `5`
from older versions load as empty. Malformed files are rejected with a message
naming the offending cell. The same files are served by `pathd` under
`/api/mazes`.

## Architecture

```mermaid
flowchart LR
    subgraph browser["Browser"]
        web["<b>web/</b><br/>Vite + React + TypeScript<br/>canvas + requestAnimationFrame replay"]
    end

    subgraph pathd["pathd (C++17)"]
        http["<b>Server</b><br/>cpp-httplib routes, CORS,<br/>2 MB limit, JSON errors"]
        api["<b>Api</b><br/>nlohmann/json parsing<br/>and validation"]
        http --> api
    end

    core["<b>pathcore</b><br/>static library, no SFML<br/>Grid · Search · MazeGenerator"]
    desktop["<b>PathfindingVisualizer</b><br/>SFML 3 desktop app"]
    mazes[("mazes/*.txt")]
    tests["<b>ctest</b><br/>pathcore_tests · pathd_tests"]

    web -- "HTTP + JSON /api/*<br/>(Vite proxy or VITE_API_URL)" --> http
    api --> core
    desktop --> core
    api -. "loads presets" .-> mazes
    desktop -. "L / S keys" .-> mazes
    tests -.-> core
    tests -.-> api
```

- **`pathcore`** owns the grid model, the four searches, maze file I/O and the
  seeded maze generator. It has no SFML or network code, so every other target
  links it directly.
- **`pathd`** is split into `Api` (pure request handling: JSON in, status and
  JSON out, unit-tested in-process) and `Server` (HTTP transport: routes,
  CORS allowlist, size and time limits, JSON bodies for every error).
- **`web/`** is a static single-page app with no UI or state libraries. It talks
  only to `/api/*`.
- **The desktop app** draws with an SFML `VertexArray` and replays the same
  `SearchResult` that `pathd` returns as JSON.

### `/api/solve` request flow

```mermaid
sequenceDiagram
    autonumber
    actor User
    participant App as web/ App + GridCanvas
    participant Proxy as Vite proxy (dev)
    participant Server as pathd Server
    participant Api as pathd Api
    participant Core as pathcore

    User->>App: Run (or edit the grid after a run)
    App->>App: toSolveRequest(algorithm), bump request epoch
    App->>Proxy: POST /api/solve (JSON grid + algorithm)
    Proxy->>Server: forward to 127.0.0.1:8080
    Server->>Server: body ≤ 2 MB (else 413), Content-Type is JSON (else 415)
    Server->>Api: solve(body)
    Api->>Api: parse JSON, check algorithm id, build Grid<br/>(2-200 per side, in-bounds walls, start ≠ end)
    alt invalid request
        Api-->>Server: 400 {"error": "..."}
    else valid
        Api->>Core: solve(grid, algorithm)
        Core-->>Api: SearchResult {visited, path, stats}
        Api-->>Server: 200 Result JSON
    end
    Server-->>Proxy: response + CORS / nosniff headers
    Proxy-->>App: JSON response
    alt stale epoch (a newer request was sent)
        App->>App: discard response
    else error
        App->>User: error banner (unreachable server is reported as such)
    else ok
        App->>User: rAF replay of visited cells, then the path, and update stats
    end
```

The Compare view follows the same flow through `POST /api/compare`, which
runs all four algorithms on one parsed grid and returns their results together.

## API reference

All endpoints are under `/api`, return `application/json`, and bind to
`127.0.0.1:8080` by default.

| Method | Path | Request body | Response |
|---|---|---|---|
| GET | `/api/health` | none | `{status: "ok", service: "pathd", version}` |
| GET | `/api/algorithms` | none | `[{id, name, optimal, description}]`, ids `dijkstra`, `astar`, `bfs`, `dfs` |
| POST | `/api/solve` | Grid + `algorithm` | Result |
| POST | `/api/compare` | Grid | `{results: [Result, ...]}`, one per algorithm |
| GET | `/api/mazes` | none | `{mazes: [{name, width, height}]}` from `--mazes-dir` |
| GET | `/api/mazes/{name}` | none | Grid |
| POST | `/api/maze/generate` | `{width, height, seed?, loops?}` | Grid + `{seed, loops}` |

**Wire formats** (coordinates are `[x, y]`, origin top left):

```jsonc
// Grid: 2-200 cells per side; walls in bounds; start and end are different cells
{ "width": 4, "height": 3, "walls": [[1, 0], [1, 1]], "start": [0, 0], "end": [3, 0] }

// Result (POST /api/solve with the grid above and "algorithm": "astar")
{
  "algorithm": "astar",
  "found": true,
  "visited": [[0,0],[0,1],[0,2],[1,2],[2,2],[2,1],[2,0],[3,0]],   // expansion order
  "path":    [[0,0],[0,1],[0,2],[1,2],[2,2],[2,1],[2,0],[3,0]],   // start to end, [] if not found
  "stats":   { "visitedCount": 8, "pathLength": 7, "elapsedMs": 0.0063 }
}

// Error (any 4xx/5xx)
{ "error": "Unknown algorithm 'nope' (expected one of: dijkstra, astar, bfs, dfs)" }
```

- `pathLength` counts steps (path cells minus one). With no path, `found` is
  `false` and `path` is empty, still with status 200.
- `generate`: `width` and `height` are 5-200, `seed` is an unsigned 32-bit
  integer (random when omitted; the seed used is returned), and `loops` is
  0-1 (default 0.1), the share of extra openings. The same seed and size always
  give the same maze.
- **Errors:** `400` invalid JSON or values, `404` unknown route or maze, `413`
  body over 2 MB, `415` POST without `Content-Type: application/json`, `500`
  unexpected failure (logged on the server).

```bash
curl -s http://127.0.0.1:8080/api/solve \
  -H 'Content-Type: application/json' \
  -d '{"width":4,"height":3,"walls":[[1,0],[1,1]],"start":[0,0],"end":[3,0],"algorithm":"astar"}'
```

## Testing

```bash
cmake --preset ci                      # Release with -Werror
cmake --build --preset ci
ctest --preset ci                      # 47 tests, under a few seconds
node scripts/smoke.mjs                 # API end to end + web build
```

- **`ctest`** runs two SFML-free doctest suites. `pathcore_tests` covers
  path-length agreement between BFS, Dijkstra and A\*, unreachable targets,
  path connectivity and wall avoidance (DFS included), maze save/load
  round-trips and legacy files, malformed-file errors, and generator
  determinism. `pathd_tests` covers every endpoint in-process (validation,
  limits, path traversal) plus real HTTP round trips (CORS, busy-port
  rejection, JSON error bodies).
- **`scripts/smoke.mjs`** (Node 22+, no dependencies) starts a built `pathd`
  on a free port, checks health, algorithms, solve, compare (pinned results on
  `mazes/maze1`), generate and the 400/404/415 error paths, stops `pathd`
  with SIGTERM (it must exit 0), then runs `npm run build` in `web/` and fails
  on any warning. Options: `--pathd PATH`, `--port N` (or `PATHD_PORT`),
  `--skip-web`. Windows has no SIGTERM, so there `pathd` is force-stopped.
- **CI** (`.github/workflows/ci.yml`, Ubuntu 24.04) runs three parallel jobs:

| Job | What it does |
|---|---|
| `core-server` | `ci` preset with `-DPF_BUILD_DESKTOP=OFF`, `ctest`, then the API smoke test |
| `web` | `npm ci` and `npm run build` (type-check + Vite) |
| `desktop` | builds the SFML app, with `build/_deps` and ccache cached |

### Build options

| Preset / option | Effect |
|---|---|
| `debug`, `release`, `ci` | Ninja builds in `build/<preset>/`; `ci` is Release with warnings as errors |
| `-DPF_BUILD_DESKTOP=OFF` | Skip the SFML app (no SFML download) |
| `-DPF_BUILD_SERVER=OFF` | Skip `pathd` (no cpp-httplib or nlohmann/json) |
| `-DPF_BUILD_TESTS=OFF` | Skip the unit tests (no doctest) |
| `-DPF_WARNINGS_AS_ERRORS=ON` | `-Werror` on project targets (set by `ci`) |

## Project layout

```text
core/       pathcore: Grid, Search (4 algorithms), MazeGenerator, maze file I/O
server/     pathd: Api (request handling), Server (HTTP), main (CLI)
app/        SFML desktop app
tests/      doctest suites for pathcore and pathd, run by ctest
web/        Vite + React + TypeScript frontend
scripts/    smoke.mjs end-to-end check
mazes/      sample maze files (served by /api/mazes)
docs/media/ screenshots and demo recording for this README
```
