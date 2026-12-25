import { useCallback, useEffect, useRef, useState } from "react";
import { type AlgorithmId, type AlgorithmInfo, type MazeSummary, type SolveResult, ApiError, api } from "./api";
import { type CompareRun, CompareView } from "./CompareView";
import { type DrawMode, type EditKind, GridCanvas } from "./GridCanvas";
import { GridModel } from "./grid";
import { Legend } from "./Legend";

const FALLBACK_ALGORITHMS: AlgorithmInfo[] = [
  { id: "dijkstra", name: "Dijkstra", optimal: true, description: "Expands cells in order of distance from the start." },
  { id: "astar", name: "A*", optimal: true, description: "Dijkstra guided by a Manhattan-distance heuristic." },
  { id: "bfs", name: "BFS", optimal: true, description: "Explores layer by layer." },
  { id: "dfs", name: "DFS", optimal: false, description: "Follows one branch as deep as possible." },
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

type View = "visualize" | "compare";
const VIEWS: { id: View; label: string; key: string }[] = [
  { id: "visualize", label: "Visualizer", key: "1" },
  { id: "compare", label: "Compare", key: "2" },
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
  // Shared maze state: both views render the same GridModel instance.
  const gridRef = useRef(new GridModel(SIZES.medium.width, SIZES.medium.height));
  const [gridVersion, setGridVersion] = useState(0);
  const [ready, setReady] = useState(false);
  const [mazeLabel, setMazeLabel] = useState("Loading maze…");
  const [view, setView] = useState<View>("visualize");
  const [algorithms, setAlgorithms] = useState<AlgorithmInfo[]>(FALLBACK_ALGORITHMS);
  const [algorithm, setAlgorithm] = useState<AlgorithmId>("astar");
  const [mazes, setMazes] = useState<MazeSummary[]>([]);
  const [preset, setPreset] = useState("");
  const [size, setSize] = useState<SizeKey>("medium");
  const [loops, setLoops] = useState(0.1);
  const [speed, setSpeed] = useState(7);
  const [drawMode, setDrawMode] = useState<DrawMode>("wall");
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState<string | null>(null);

  // Visualizer state.
  const [run, setRun] = useState<RunInfo | null>(null);
  const [runId, setRunId] = useState(0);
  const [instant, setInstant] = useState(false);
  const [replaying, setReplaying] = useState(false);

  // Compare state survives view switches; it is cleared only when the maze changes.
  const [compareRun, setCompareRun] = useState<CompareRun | null>(null);
  const [compareRunId, setCompareRunId] = useState(0);
  const [comparing, setComparing] = useState(false);

  // Live re-solve: once a result is on screen, edits re-run the search
  // instantly. Only one request is in flight; a newer edit queues one more.
  const liveRef = useRef({ inFlight: false, pending: false });
  const algorithmRef = useRef(algorithm);
  algorithmRef.current = algorithm;
  // Bumped whenever results go stale (maze replaced or edited, results cleared),
  // so a response that arrives afterwards is discarded instead of resurrecting them.
  const epochRef = useRef(0);
  const compareEpochRef = useRef(0);

  const replaceGrid = useCallback((grid: GridModel, label: string) => {
    epochRef.current++;
    compareEpochRef.current++;
    gridRef.current = grid;
    setGridVersion((v) => v + 1);
    setRun(null);
    setReplaying(false);
    setCompareRun(null);
    setMazeLabel(label);
    setReady(true);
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

  const runCompare = useCallback(async () => {
    const epoch = compareEpochRef.current;
    setComparing(true);
    try {
      const started = performance.now();
      const results = await api.compare(gridRef.current.toGridRequest());
      if (epoch !== compareEpochRef.current) return;
      setCompareRun({ results, roundTripMs: performance.now() - started });
      setCompareRunId((id) => id + 1);
      setError(null);
    } catch (err) {
      if (epoch === compareEpochRef.current) setError(errorMessage(err));
    } finally {
      setComparing(false);
    }
  }, []);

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

  const clearCompare = useCallback(() => {
    compareEpochRef.current++;
    setCompareRun(null);
  }, []);

  const clearWalls = useCallback(() => {
    gridRef.current.clearWalls();
    setGridVersion((v) => v + 1);
    clearPath();
    clearCompare();
    setMazeLabel(`Empty grid · ${gridRef.current.width}×${gridRef.current.height}`);
    setPreset("");
  }, [clearCompare, clearPath]);

  const onEdit = useCallback(
    (_kind: EditKind) => {
      // The maze changed, so any comparison is stale; its canvases redraw on switch.
      if (compareRun) clearCompare();
      if (run && !replaying) void liveSolve();
      else if (run) clearPath();
    },
    [clearCompare, clearPath, compareRun, liveSolve, replaying, run],
  );

  const switchView = useCallback(
    (next: View) => {
      setView(next);
      // Entering Compare with nothing to show starts a race straight away.
      if (next === "compare" && ready && !compareRun && !comparing && !error) void runCompare();
    },
    [compareRun, comparing, error, ready, runCompare],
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
        if (!cancelled) {
          setError(errorMessage(err));
          setMazeLabel("Offline · empty grid");
          setReady(true);
        }
      }
    })();
    return () => {
      cancelled = true;
    };
  }, [replaceGrid]);

  // Keyboard shortcuts: Space/Enter run, C clear, G generate, 1/2 switch view.
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      const tag = (e.target as HTMLElement | null)?.tagName ?? "";
      if (["INPUT", "SELECT", "TEXTAREA"].includes(tag)) return;
      // A focused button already activates on Space/Enter.
      if (tag === "BUTTON" && (e.key === " " || e.key === "Enter")) return;
      if (e.ctrlKey || e.metaKey || e.altKey) return;
      if (e.key === " " || e.key === "Enter") {
        e.preventDefault();
        void (view === "compare" ? runCompare() : runSearch());
      } else if (e.key === "c" || e.key === "C") {
        if (view === "compare") clearCompare();
        else clearPath();
      } else if (e.key === "g" || e.key === "G") void generate();
      else if (e.key === "1") switchView("visualize");
      else if (e.key === "2") switchView("compare");
    };
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, [clearCompare, clearPath, generate, runCompare, runSearch, switchView, view]);

  const onReplayDone = useCallback(() => setReplaying(false), []);
  const grid = gridRef.current;
  const current = algorithms.find((a) => a.id === algorithm);
  const stats = run?.result.stats;
  const isCompare = view === "compare";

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
        <nav className="tabs" role="tablist" aria-label="View">
          {VIEWS.map((v) => (
            <button
              key={v.id}
              role="tab"
              id={`tab-${v.id}`}
              aria-selected={view === v.id}
              aria-controls={`view-${v.id}`}
              className={`tab ${view === v.id ? "active" : ""}`}
              onClick={() => switchView(v.id)}
              title={`${v.label} (${v.key})`}
            >
              {v.label}
            </button>
          ))}
        </nav>
        <div className="maze-label">{mazeLabel}</div>
      </header>

      <section className="toolbar" aria-label="Controls">
        {isCompare ? (
          <div className="group">
            <button className="btn primary" onClick={() => void runCompare()} disabled={comparing || !ready}>
              {compareRun ? "Race again" : "Compare all"}
            </button>
            <button className="btn" onClick={clearCompare} disabled={!compareRun}>
              Clear
            </button>
          </div>
        ) : (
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
            <button className="btn primary" onClick={() => void runSearch()} disabled={busy || !ready}>
              Run
            </button>
            <button className="btn" onClick={clearPath} disabled={!run}>
              Clear
            </button>
            <button className="btn ghost" onClick={clearWalls}>
              Reset walls
            </button>
          </div>
        )}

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
          {!isCompare && (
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
          )}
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

      {/* Both views stay mounted so switching is instant and replays keep their state. */}
      <main className="stage" id="view-visualize" role="tabpanel" aria-labelledby="tab-visualize" hidden={isCompare}>
        <Legend className="stage-legend" />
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

      <main className="compare-stage" id="view-compare" role="tabpanel" aria-labelledby="tab-compare" hidden={!isCompare}>
        <CompareView
          grid={grid}
          gridVersion={gridVersion}
          algorithms={algorithms}
          run={compareRun}
          runId={compareRunId}
          loading={comparing}
          error={error}
          speed={speed}
          onRun={() => void runCompare()}
        />
      </main>

      <footer className="stats" aria-live="polite" hidden={isCompare}>
        <Stat label="Algorithm" value={current?.name ?? algorithm} hint={current?.optimal === false ? "not optimal" : "optimal"} />
        <Stat label="Visited" value={stats ? stats.visitedCount.toLocaleString() : "—"} />
        <Stat
          label="Path length"
          value={run ? (run.result.found ? run.result.stats.pathLength.toLocaleString() : "no path") : "—"}
          accent={run?.result.found === true}
        />
        <Stat label="Search time" value={stats ? `${stats.elapsedMs.toFixed(3)} ms` : "—"} />
        <Stat label="Round trip" value={run ? `${run.roundTripMs.toFixed(0)} ms` : "—"} />
        <div className="hint">
          Drag to draw · drag <i className="dot start" /> <i className="dot end" /> to move · <kbd>Space</kbd> run · <kbd>G</kbd>{" "}
          maze · <kbd>C</kbd> clear · <kbd>2</kbd> compare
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
