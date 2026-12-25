import { useEffect, useState } from "react";
import type { AlgorithmInfo, SolveResult } from "./api";
import { CompareChart } from "./CompareChart";
import { GridCanvas } from "./GridCanvas";
import type { GridModel } from "./grid";
import { Legend } from "./Legend";

export interface CompareRun {
  results: SolveResult[];
  roundTripMs: number;
}

interface Props {
  grid: GridModel;
  gridVersion: number;
  algorithms: AlgorithmInfo[];
  run: CompareRun | null;
  runId: number;
  loading: boolean;
  error: string | null;
  speed: number;
  onRun: () => void;
}

/** Loading UI appears only if a request takes longer than this, to avoid flashing. */
const LOADING_DELAY_MS = 150;

export function CompareView({ grid, gridVersion, algorithms, run, runId, loading, error, speed, onRun }: Props) {
  const [showLoading, setShowLoading] = useState(false);
  useEffect(() => {
    if (!loading) {
      setShowLoading(false);
      return;
    }
    const timer = window.setTimeout(() => setShowLoading(true), LOADING_DELAY_MS);
    return () => window.clearTimeout(timer);
  }, [loading]);

  const names = Object.fromEntries(algorithms.map((a) => [a.id, a.name]));
  const results = run?.results ?? [];
  const found = results.filter((r) => r.found);
  const fewestVisited = Math.min(...results.map((r) => r.stats.visitedCount));
  const shortestPath = Math.min(...found.map((r) => r.stats.pathLength));
  const totalCells = grid.width * grid.height;
  const serverMs = results.reduce((sum, r) => sum + r.stats.elapsedMs, 0);

  return (
    <div className="compare">
      <div className="panels-wrap">
        <div className="panels">
          {algorithms.map((algo) => {
            const result = results.find((r) => r.algorithm === algo.id) ?? null;
            const badges: { text: string; tone: "accent" | "muted" | "warn" }[] = [];
            if (result) {
              if (result.stats.visitedCount === fewestVisited) badges.push({ text: "Fewest visited", tone: "accent" });
              if (result.found && result.stats.pathLength === shortestPath) badges.push({ text: "Shortest path", tone: "accent" });
              if (!result.found) badges.push({ text: "No path", tone: "warn" });
            }
            if (!algo.optimal) badges.push({ text: "Not optimal", tone: "muted" });
            return (
              <ComparePanel
                key={algo.id}
                info={algo}
                grid={grid}
                gridVersion={gridVersion}
                result={result}
                runId={runId}
                speed={speed}
                badges={badges}
              />
            );
          })}
        </div>

        {!run && !showLoading && (
          <div className="overlay">
            <div className="empty-card">
              <h2>Race all four algorithms</h2>
              <p>
                Dijkstra, A*, BFS and DFS solve this exact maze in one <code>/api/compare</code> call, then replay side by side
                at the same speed.
              </p>
              {error && <p className="empty-error">{error}</p>}
              <button className="btn primary" onClick={onRun} disabled={loading}>
                {error ? "Retry" : "Compare all"}
              </button>
              <span className="empty-hint">
                or press <kbd>Space</kbd>
              </span>
            </div>
          </div>
        )}
        {showLoading && (
          <div className="overlay">
            <div className="loading-card" role="status">
              <span className="spinner" aria-hidden="true" />
              Solving with all four algorithms…
            </div>
          </div>
        )}
      </div>

      <aside className="sidebar" aria-label="Comparison summary">
        <section className="card">
          <h3>Summary</h3>
          <dl className="summary">
            <div>
              <dt>Grid</dt>
              <dd>
                {grid.width}×{grid.height}
              </dd>
            </div>
            <div>
              <dt>Server time</dt>
              <dd>{run ? `${serverMs.toFixed(2)} ms` : "—"}</dd>
            </div>
            <div>
              <dt>Round trip</dt>
              <dd>{run ? `${run.roundTripMs.toFixed(0)} ms` : "—"}</dd>
            </div>
          </dl>
        </section>

        <section className="card">
          <h3>Comparison</h3>
          {run ? (
            <CompareChart results={results} names={names} totalCells={totalCells} />
          ) : (
            <div className="chart-placeholder">
              {[72, 38, 72, 55].map((w, i) => (
                <span key={i} className="skeleton" style={{ width: `${w}%` }} />
              ))}
              <p>Bars appear after the first comparison.</p>
            </div>
          )}
        </section>

        <section className="card">
          <h3>Legend</h3>
          <Legend className="vertical" />
        </section>
      </aside>
    </div>
  );
}

interface PanelProps {
  info: AlgorithmInfo;
  grid: GridModel;
  gridVersion: number;
  result: SolveResult | null;
  runId: number;
  speed: number;
  badges: { text: string; tone: "accent" | "muted" | "warn" }[];
}

function ComparePanel({ info, grid, gridVersion, result, runId, speed, badges }: PanelProps) {
  const [progress, setProgress] = useState({ visited: 0, path: 0 });
  const [done, setDone] = useState(false);

  // A new run (or cleared result) restarts the counters.
  useEffect(() => {
    setProgress({ visited: 0, path: 0 });
    setDone(false);
  }, [result, runId]);

  const visitedText = result ? progress.visited.toLocaleString() : "—";
  // The replay reports path *cells* revealed; path length is measured in steps (cells - 1).
  const pathSteps = result && done ? result.stats.pathLength : Math.max(0, progress.path - 1);
  const pathText = !result ? "—" : !result.found && done ? "no path" : progress.path ? pathSteps.toLocaleString() : "…";

  return (
    <article className={`panel ${done ? "done" : ""}`} aria-label={`${info.name} result`}>
      <header className="panel-header">
        <div className="panel-title">
          <h2>{info.name}</h2>
          <span className="panel-desc">{info.description}</span>
        </div>
        <div className="badges">
          {badges
            .filter((b) => b.tone === "muted" || done)
            .map((b) => (
              <span key={b.text} className={`badge ${b.tone}`}>
                {b.text}
              </span>
            ))}
        </div>
      </header>
      <div className="panel-canvas">
        <GridCanvas
          grid={grid}
          gridVersion={gridVersion}
          result={result}
          runId={runId}
          instant={false}
          speed={speed}
          readOnly
          onProgress={(visited, path) => setProgress({ visited, path })}
          onReplayDone={() => setDone(true)}
          label={`${info.name} search replay`}
        />
      </div>
      <footer className="panel-stats">
        <span>
          <em>Visited</em> {visitedText}
        </span>
        <span>
          <em>Path</em> <b className={result?.found && done ? "accent" : ""}>{pathText}</b>
        </span>
        <span>
          <em>Time</em> {result ? `${result.stats.elapsedMs.toFixed(3)} ms` : "—"}
        </span>
      </footer>
    </article>
  );
}
