import { useCallback, useEffect, useRef, useState } from "react";
import { type AlgorithmId, type AlgorithmInfo, type MazeSummary, type SolveResult, ApiError, api } from "./api";
import { type DrawMode, type EditKind, GridCanvas } from "./GridCanvas";
import { GridModel } from "./grid";

const FALLBACK_ALGORITHMS: AlgorithmInfo[] = [
  { id: "astar", name: "A*", optimal: true, description: "" },
  { id: "dijkstra", name: "Dijkstra", optimal: true, description: "" },
  { id: "bfs", name: "BFS", optimal: true, description: "" },
  { id: "dfs", name: "DFS", optimal: false, description: "" },
];

const SIZES = {
  small: { label: "Small · 31×19", width: 31, height: 19 },
  medium: { label: "Medium · 51×31", width: 51, height: 31 },
  large: { label: "Large · 81×49", width: 81, height: 49 },
  huge: { label: "Huge · 121×71", width: 121, height: 71 },
} as const;
type SizeKey = keyof typeof SIZES;

const DRAW_MODES: { id: DrawMode; label: string }[] = [
  { id: "wall", label: "Walls" },
  { id: "start", label: "Start" },
  { id: "end", label: "End" },
];

interface RunInfo {
  result: SolveResult;
  roundTripMs: number;
}

function errorMessage(err: unknown): string {
  if (err instanceof ApiError) return err.message;
  if (err instanceof Error) return err.message;
  return String(err);
}

export default function App() {
  const gridRef = useRef(new GridModel(SIZES.medium.width, SIZES.medium.height));
  const [gridVersion, setGridVersion] = useState(0);
  const [algorithms, setAlgorithms] = useState<AlgorithmInfo[]>(FALLBACK_ALGORITHMS);
  const [algorithm, setAlgorithm] = useState<AlgorithmId>("astar");
  const [mazes, setMazes] = useState<MazeSummary[]>([]);
  const [preset, setPreset] = useState("");
  const [size, setSize] = useState<SizeKey>("medium");
  const [loops, setLoops] = useState(0.1);
  const [speed, setSpeed] = useState(7);
  const [drawMode, setDrawMode] = useState<DrawMode>("wall");
  const [run, setRun] = useState<RunInfo | null>(null);
  const [runId, setRunId] = useState(0);
  const [instant, setInstant] = useState(false);
  const [replaying, setReplaying] = useState(false);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const [mazeLabel, setMazeLabel] = useState("Empty grid");

  // Live re-solve: once a result is on screen, edits re-run the search
  // instantly. Only one request is in flight; a newer edit queues one more.
  const liveRef = useRef({ inFlight: false, pending: false });
  const algorithmRef = useRef(algorithm);
  algorithmRef.current = algorithm;
  // Bumped whenever the grid is replaced or results are cleared, so a response
  // that arrives afterwards is discarded instead of resurrecting stale output.
  const epochRef = useRef(0);

  const replaceGrid = useCallback((grid: GridModel, label: string) => {
    epochRef.current++;
    gridRef.current = grid;
    setGridVersion((v) => v + 1);
    setRun(null);
    setReplaying(false);
    setMazeLabel(label);
  }, []);

  const solve = useCallback(async (animate: boolean) => {
    const epoch = epochRef.current;
    const started = performance.now();
    const result = await api.solve(gridRef.current.toSolveRequest(algorithmRef.current));
    if (epoch !== epochRef.current) return;
    setRun({ result, roundTripMs: performance.now() - started });
    setInstant(!animate);
    setReplaying(animate);
    setRunId((id) => id + 1);
    setError(null);
  }, []);

  const runSearch = useCallback(async () => {
    setBusy(true);
    try {
      await solve(true);
    } catch (err) {
      setError(errorMessage(err));
    } finally {
      setBusy(false);
    }
  }, [solve]);

  const liveSolve = useCallback(async () => {
    const live = liveRef.current;
    if (live.inFlight) {
      live.pending = true;
      return;
    }
    live.inFlight = true;
    try {
      do {
        live.pending = false;
        await solve(false);
      } while (live.pending);
    } catch (err) {
      setError(errorMessage(err));
    } finally {
      live.inFlight = false;
    }
  }, [solve]);

  const generate = useCallback(async () => {
    setBusy(true);
    try {
      const { width, height } = SIZES[size];
      const maze = await api.generate(width, height, loops);
      replaceGrid(GridModel.fromDto(maze), `Generated ${width}×${height} · seed ${maze.seed}`);
      setPreset("");
      setError(null);
    } catch (err) {
      setError(errorMessage(err));
    } finally {
      setBusy(false);
    }
  }, [loops, replaceGrid, size]);

  const loadPreset = useCallback(
    async (name: string) => {
      setPreset(name);
      if (!name) return;
      setBusy(true);
      try {
        const maze = await api.maze(name);
        replaceGrid(GridModel.fromDto(maze), `${maze.name} · ${maze.width}×${maze.height}`);
        setError(null);
      } catch (err) {
        setError(errorMessage(err));
      } finally {
        setBusy(false);
      }
    },
    [replaceGrid],
  );

  const clearPath = useCallback(() => {
    epochRef.current++;
    setRun(null);
    setReplaying(false);
  }, []);

  const clearWalls = useCallback(() => {
    gridRef.current.clearWalls();
    setGridVersion((v) => v + 1);
    clearPath();
    setMazeLabel(`Empty grid · ${gridRef.current.width}×${gridRef.current.height}`);
    setPreset("");
  }, [clearPath]);

  const onEdit = useCallback(
    (_kind: EditKind) => {
      if (run && !replaying) void liveSolve();
      else if (run) clearPath();
    },
    [clearPath, liveSolve, replaying, run],
  );

  // Initial load: algorithm metadata, preset list and a first maze to look at.
  useEffect(() => {
    let cancelled = false;
    (async () => {
      try {
        const [algos, list] = await Promise.all([api.algorithms(), api.mazes()]);
        if (cancelled) return;
        setAlgorithms(algos);
        setMazes(list);
        const { width, height } = SIZES.medium;
        const maze = await api.generate(width, height, 0.1);
        if (cancelled) return;
        replaceGrid(GridModel.fromDto(maze), `Generated ${width}×${height} · seed ${maze.seed}`);
      } catch (err) {
        if (!cancelled) setError(errorMessage(err));
      }
    })();
    return () => {
      cancelled = true;
    };
  }, [replaceGrid]);

  // Keyboard shortcuts: Space/Enter run, C clear, G generate.
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      const target = e.target as HTMLElement | null;
      if (target && ["INPUT", "SELECT", "TEXTAREA"].includes(target.tagName)) return;
      if (e.ctrlKey || e.metaKey || e.altKey) return;
      if (e.key === " " || e.key === "Enter") {
        e.preventDefault();
        void runSearch();
      } else if (e.key === "c" || e.key === "C") clearPath();
      else if (e.key === "g" || e.key === "G") void generate();
    };
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, [clearPath, generate, runSearch]);

  const onReplayDone = useCallback(() => setReplaying(false), []);
  const grid = gridRef.current;
  const current = algorithms.find((a) => a.id === algorithm);
  const stats = run?.result.stats;

  return (
    <div className="app">
      <header className="header">
        <div className="brand">
          <span className="logo" aria-hidden="true" />
          <div>
            <h1>Pathfinding Visualizer</h1>
            <p className="subtitle">C++ search engine · pathd API · canvas replay</p>
          </div>
        </div>
        <div className="maze-label">{mazeLabel}</div>
      </header>

      <section className="toolbar" aria-label="Controls">
        <div className="group">
          <label className="field">
            <span>Algorithm</span>
            <select value={algorithm} onChange={(e) => setAlgorithm(e.target.value as AlgorithmId)}>
              {algorithms.map((a) => (
                <option key={a.id} value={a.id}>
                  {a.name}
                </option>
              ))}
            </select>
          </label>
          <button className="btn primary" onClick={() => void runSearch()} disabled={busy}>
            Run
          </button>
          <button className="btn" onClick={clearPath} disabled={!run}>
            Clear
          </button>
          <button className="btn ghost" onClick={clearWalls}>
            Reset walls
          </button>
        </div>

        <div className="group">
          <label className="field">
            <span>Size</span>
            <select value={size} onChange={(e) => setSize(e.target.value as SizeKey)}>
              {Object.entries(SIZES).map(([key, s]) => (
                <option key={key} value={key}>
                  {s.label}
                </option>
              ))}
            </select>
          </label>
          <label className="field slider">
            <span>Loops {Math.round(loops * 100)}%</span>
            <input type="range" min={0} max={1} step={0.05} value={loops} onChange={(e) => setLoops(Number(e.target.value))} />
          </label>
          <button className="btn" onClick={() => void generate()} disabled={busy}>
            Generate maze
          </button>
          <label className="field">
            <span>Preset</span>
            <select value={preset} onChange={(e) => void loadPreset(e.target.value)} disabled={mazes.length === 0}>
              <option value="">{mazes.length ? "Choose…" : "None"}</option>
              {mazes.map((m) => (
                <option key={m.name} value={m.name}>
                  {m.name} ({m.width}×{m.height})
                </option>
              ))}
            </select>
          </label>
        </div>

        <div className="group">
          <label className="field slider">
            <span>Speed {speed === 10 ? "max" : speed}</span>
            <input type="range" min={1} max={10} step={1} value={speed} onChange={(e) => setSpeed(Number(e.target.value))} />
          </label>
          <div className="segmented" role="radiogroup" aria-label="Draw mode">
            {DRAW_MODES.map((m) => (
              <button
                key={m.id}
                role="radio"
                aria-checked={drawMode === m.id}
                className={`seg ${m.id} ${drawMode === m.id ? "active" : ""}`}
                onClick={() => setDrawMode(m.id)}
              >
                {m.label}
              </button>
            ))}
          </div>
        </div>
      </section>

      {error && (
        <div className="error" role="alert">
          {error}
          <button className="dismiss" onClick={() => setError(null)} aria-label="Dismiss error">
            ×
          </button>
        </div>
      )}

      <main className="stage">
        <GridCanvas
          grid={grid}
          gridVersion={gridVersion}
          result={run?.result ?? null}
          runId={runId}
          instant={instant}
          speed={speed}
          drawMode={drawMode}
          onEdit={onEdit}
          onReplayDone={onReplayDone}
        />
      </main>

      <footer className="stats" aria-live="polite">
        <Stat label="Algorithm" value={current?.name ?? algorithm} hint={current?.optimal === false ? "not optimal" : "optimal"} />
        <Stat label="Visited" value={stats ? stats.visitedCount.toLocaleString() : "—"} />
        <Stat
          label="Path length"
          value={run ? (run.result.found ? stats!.pathLength.toLocaleString() : "no path") : "—"}
          accent={run?.result.found === true}
        />
        <Stat label="Search time" value={stats ? `${stats.elapsedMs.toFixed(3)} ms` : "—"} />
        <Stat label="Round trip" value={run ? `${run.roundTripMs.toFixed(0)} ms` : "—"} />
        <div className="hint">
          Drag to draw · drag <i className="dot start" /> <i className="dot end" /> to move · <kbd>Space</kbd> run · <kbd>G</kbd> maze · <kbd>C</kbd> clear
          {run && !replaying ? " · live re-solve on edit" : ""}
        </div>
      </footer>
    </div>
  );
}

function Stat({ label, value, hint, accent }: { label: string; value: string; hint?: string; accent?: boolean }) {
  return (
    <div className="stat">
      <span className="stat-label">{label}</span>
      <span className={`stat-value ${accent ? "accent" : ""}`}>{value}</span>
      {hint && <span className="stat-hint">{hint}</span>}
    </div>
  );
}
