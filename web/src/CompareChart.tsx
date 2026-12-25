import { useState } from "react";
import type { SolveResult } from "./api";

/** Bar fills validated (dataviz validate_palette, dark mode) on the #0b0d12 panel surface. */
const BAR_COLORS = { visited: "#3a74c0", path: "#02aecb" } as const;

type Metric = "visited" | "path";

interface Props {
  results: SolveResult[];
  names: Record<string, string>;
  totalCells: number;
}

interface Row {
  id: string;
  name: string;
  value: number | null;
  tooltip: string;
}

/**
 * Two small-multiple horizontal bar charts (cells visited, path length).
 * The measures differ by orders of magnitude, so each gets its own scale.
 */
export function CompareChart({ results, names, totalCells }: Props) {
  const shortest = Math.min(...results.filter((r) => r.found).map((r) => r.stats.pathLength));

  const visitedRows: Row[] = results.map((r) => ({
    id: r.algorithm,
    name: names[r.algorithm] ?? r.algorithm,
    value: r.stats.visitedCount,
    tooltip: `${r.stats.visitedCount.toLocaleString()} cells visited · ${((r.stats.visitedCount / totalCells) * 100).toFixed(1)}% of the grid`,
  }));
  const pathRows: Row[] = results.map((r) => {
    const extra = r.stats.pathLength - shortest;
    return {
      id: r.algorithm,
      name: names[r.algorithm] ?? r.algorithm,
      value: r.found ? r.stats.pathLength : null,
      tooltip: r.found
        ? `${r.stats.pathLength.toLocaleString()} steps · ${extra === 0 ? "shortest" : `+${extra.toLocaleString()} vs shortest`}`
        : "No path found",
    };
  });

  return (
    <div className="chart">
      <BarPanel title="Cells visited" metric="visited" rows={visitedRows} />
      <BarPanel title="Path length" metric="path" rows={pathRows} />
      {/* Wrapped: tables ignore the 1px sr-only box and would widen the page. */}
      <div className="sr-only">
        <table>
          <caption>Algorithm comparison</caption>
          <thead>
            <tr>
              <th scope="col">Algorithm</th>
              <th scope="col">Cells visited</th>
              <th scope="col">Path length</th>
              <th scope="col">Search time (ms)</th>
            </tr>
          </thead>
          <tbody>
            {results.map((r) => (
              <tr key={r.algorithm}>
                <th scope="row">{names[r.algorithm] ?? r.algorithm}</th>
                <td>{r.stats.visitedCount}</td>
                <td>{r.found ? r.stats.pathLength : "no path"}</td>
                <td>{r.stats.elapsedMs.toFixed(3)}</td>
              </tr>
            ))}
          </tbody>
        </table>
      </div>
    </div>
  );
}

function BarPanel({ title, metric, rows }: { title: string; metric: Metric; rows: Row[] }) {
  const [hovered, setHovered] = useState<string | null>(null);
  const max = Math.max(1, ...rows.map((r) => r.value ?? 0));

  return (
    <figure className="bar-panel" aria-hidden="true">
      <figcaption>{title}</figcaption>
      <div className="bars">
        {rows.map((row) => {
          const pct = row.value === null ? 0 : Math.max(0.5, (row.value / max) * 100);
          return (
            <div
              key={row.id}
              className={`bar-row ${hovered === row.id ? "hovered" : ""}`}
              onPointerEnter={() => setHovered(row.id)}
              onPointerLeave={() => setHovered((h) => (h === row.id ? null : h))}
            >
              <span className="bar-label">{row.name}</span>
              <div className="bar-track">
                {/* Bars scale within the track minus a gutter that keeps the value label inside. */}
                <div
                  className="bar"
                  style={{ width: `calc((100% - var(--label-gutter, 56px)) * ${pct / 100})`, background: BAR_COLORS[metric] }}
                />
                <span className="bar-value">{row.value === null ? "no path" : row.value.toLocaleString()}</span>
              </div>
              {hovered === row.id && (
                <div className="tooltip" role="tooltip">
                  <strong>{row.name}</strong> {row.tooltip}
                </div>
              )}
            </div>
          );
        })}
      </div>
    </figure>
  );
}
