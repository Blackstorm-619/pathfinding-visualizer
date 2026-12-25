import { useCallback, useEffect, useLayoutEffect, useRef, useState } from "react";
import type { Point, SolveResult } from "./api";
import { type GridModel, lineCells, samePoint } from "./grid";

export type DrawMode = "wall" | "start" | "end";
export type EditKind = "walls" | "marker";

/** Visited cells revealed per animation frame, indexed by speed level 1..10. */
const CELLS_PER_FRAME = [1, 2, 4, 6, 10, 16, 25, 40, 64, 100];
/** The final path is drawn in at most this many frames regardless of length. */
const PATH_FRAMES = 45;
const VISITED_SHADES = 24;

export const COLORS = {
  gap: "#050507",
  empty: "#0d1016",
  wall: "#2b3140",
  path: "#22d3ee",
  start: "#34d399",
  end: "#f472b6",
};

// Visited cells shade from deep teal (early) to a brighter teal (late) so the
// search frontier reads clearly in screenshots.
export const VISITED_COLORS = Array.from({ length: VISITED_SHADES }, (_, i) => {
  const t = i / (VISITED_SHADES - 1);
  const mix = (a: number, b: number) => Math.round(a + (b - a) * t);
  return `rgb(${mix(8, 14)}, ${mix(47, 102)}, ${mix(58, 122)})`;
});

const OVERLAY_NONE = 0;
const OVERLAY_PATH = 255;

interface Props {
  grid: GridModel;
  /** Bumped by the parent whenever the grid is replaced or edited outside the canvas. */
  gridVersion: number;
  result: SolveResult | null;
  /** Bumped to (re)start the replay of `result`. */
  runId: number;
  /** Show `result` immediately without animating (live re-solve while editing). */
  instant: boolean;
  speed: number;
  drawMode?: DrawMode;
  /** Disables editing (compare panels). */
  readOnly?: boolean;
  onEdit?: (kind: EditKind) => void;
  onReplayDone?: () => void;
  /** Called each animation frame with the number of visited and path cells revealed so far. */
  onProgress?: (visited: number, path: number) => void;
  label?: string;
}

type Drag = { kind: "paint"; value: boolean; last: Point } | { kind: "marker"; which: "start" | "end" };

export function GridCanvas({
  grid,
  gridVersion,
  result,
  runId,
  instant,
  speed,
  drawMode = "wall",
  readOnly = false,
  onEdit,
  onReplayDone,
  onProgress,
  label,
}: Props) {
  const wrapRef = useRef<HTMLDivElement>(null);
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const overlayRef = useRef<Uint8Array>(new Uint8Array(0));
  const cellRef = useRef(8);
  const dragRef = useRef<Drag | null>(null);
  const speedRef = useRef(speed);
  const [box, setBox] = useState({ width: 0, height: 0 });
  const [hoverMarker, setHoverMarker] = useState(false);
  const [draggingMarker, setDraggingMarker] = useState(false);

  speedRef.current = speed;
  const callbacksRef = useRef({ onReplayDone, onProgress });
  callbacksRef.current = { onReplayDone, onProgress };

  // Track the available space so the grid always fits without scrolling.
  useLayoutEffect(() => {
    const wrap = wrapRef.current;
    if (!wrap) return;
    const observer = new ResizeObserver(([entry]) => {
      if (!entry) return;
      const { width, height } = entry.contentRect;
      setBox({ width: Math.floor(width), height: Math.floor(height) });
    });
    observer.observe(wrap);
    return () => observer.disconnect();
  }, []);

  const drawCell = useCallback(
    (ctx: CanvasRenderingContext2D, x: number, y: number) => {
      const cell = cellRef.current;
      const gap = cell >= 6 ? 1 : 0;
      const px = x * cell;
      const py = y * cell;
      const i = grid.index(x, y);
      const overlay = overlayRef.current[i] ?? OVERLAY_NONE;

      let color = COLORS.empty;
      if (grid.walls[i] === 1) color = COLORS.wall;
      else if (overlay === OVERLAY_PATH) color = COLORS.path;
      else if (overlay !== OVERLAY_NONE) color = VISITED_COLORS[overlay - 1] ?? COLORS.empty;

      ctx.fillStyle = COLORS.gap;
      ctx.fillRect(px, py, cell, cell);
      ctx.fillStyle = color;
      ctx.fillRect(px + gap, py + gap, cell - gap, cell - gap);

      const isStart = samePoint(grid.start, [x, y]);
      if (isStart || samePoint(grid.end, [x, y])) {
        const markerColor = isStart ? COLORS.start : COLORS.end;
        // Keep markers visible on dense grids by letting them overhang the cell slightly.
        const r = Math.max(cell * 0.38, Math.min(4.5, cell * 0.7));
        ctx.save();
        ctx.shadowColor = markerColor;
        ctx.shadowBlur = Math.min(12, cell);
        ctx.fillStyle = markerColor;
        ctx.beginPath();
        ctx.arc(px + cell / 2 + gap / 2, py + cell / 2 + gap / 2, r, 0, Math.PI * 2);
        ctx.fill();
        ctx.restore();
      }
    },
    [grid],
  );

  const context = useCallback((): CanvasRenderingContext2D | null => {
    return canvasRef.current?.getContext("2d") ?? null;
  }, []);

  const redrawAll = useCallback(() => {
    const ctx = context();
    if (!ctx) return;
    for (let y = 0; y < grid.height; y++) {
      for (let x = 0; x < grid.width; x++) drawCell(ctx, x, y);
    }
  }, [context, drawCell, grid]);

  // Markers have a glow that bleeds into neighbours, so redraw a 3x3 block.
  const redrawAround = useCallback(
    (ctx: CanvasRenderingContext2D, [cx, cy]: Point) => {
      for (let y = cy - 1; y <= cy + 1; y++) {
        for (let x = cx - 1; x <= cx + 1; x++) if (grid.inBounds(x, y)) drawCell(ctx, x, y);
      }
      for (const m of [grid.start, grid.end]) {
        if (Math.abs(m[0] - cx) <= 2 && Math.abs(m[1] - cy) <= 2) drawCell(ctx, m[0], m[1]);
      }
    },
    [drawCell, grid],
  );

  // Size the canvas backing store for crisp cells on high-DPI screens.
  useLayoutEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas || box.width === 0 || box.height === 0) return;
    const cell = Math.max(2, Math.floor(Math.min(box.width / grid.width, box.height / grid.height)));
    cellRef.current = cell;
    const dpr = window.devicePixelRatio || 1;
    const cssW = cell * grid.width;
    const cssH = cell * grid.height;
    canvas.style.width = `${cssW}px`;
    canvas.style.height = `${cssH}px`;
    canvas.width = Math.round(cssW * dpr);
    canvas.height = Math.round(cssH * dpr);
    context()?.setTransform(dpr, 0, 0, dpr, 0, 0);
    if (overlayRef.current.length !== grid.width * grid.height) {
      overlayRef.current = new Uint8Array(grid.width * grid.height);
    }
    redrawAll();
  }, [box, grid, gridVersion, context, redrawAll]);

  // Replay the result: visited cells first, then the path.
  useEffect(() => {
    const overlay = new Uint8Array(grid.width * grid.height);
    overlayRef.current = overlay;
    redrawAll();
    if (!result) return;

    const shade = (i: number) => 1 + Math.min(VISITED_SHADES - 1, Math.floor((i / Math.max(1, result.visited.length)) * VISITED_SHADES));
    const mark = (p: Point, value: number) => {
      if (grid.inBounds(p[0], p[1])) overlay[grid.index(p[0], p[1])] = value;
    };

    if (instant) {
      result.visited.forEach((p, i) => mark(p, shade(i)));
      for (const p of result.path) mark(p, OVERLAY_PATH);
      redrawAll();
      callbacksRef.current.onProgress?.(result.visited.length, result.path.length);
      callbacksRef.current.onReplayDone?.();
      return;
    }

    let visitedShown = 0;
    let pathShown = 0;
    const pathStep = Math.max(1, Math.ceil(result.path.length / PATH_FRAMES));
    let frame = 0;

    const step = () => {
      const ctx = context();
      if (!ctx) return;
      if (visitedShown < result.visited.length) {
        const level = Math.min(10, Math.max(1, Math.round(speedRef.current)));
        const end = Math.min(result.visited.length, visitedShown + (CELLS_PER_FRAME[level - 1] ?? 1));
        for (; visitedShown < end; visitedShown++) {
          const p = result.visited[visitedShown];
          if (!p) continue;
          mark(p, shade(visitedShown));
          drawCell(ctx, p[0], p[1]);
        }
      } else if (pathShown < result.path.length) {
        const end = Math.min(result.path.length, pathShown + pathStep);
        for (; pathShown < end; pathShown++) {
          const p = result.path[pathShown];
          if (!p) continue;
          mark(p, OVERLAY_PATH);
          redrawAround(ctx, p);
        }
      } else {
        callbacksRef.current.onReplayDone?.();
        return;
      }
      callbacksRef.current.onProgress?.(visitedShown, pathShown);
      // Markers can overhang neighbouring cells, which this frame may have painted over.
      drawCell(ctx, grid.start[0], grid.start[1]);
      drawCell(ctx, grid.end[0], grid.end[1]);
      frame = requestAnimationFrame(step);
    };
    frame = requestAnimationFrame(step);
    return () => cancelAnimationFrame(frame);
    // Deliberately keyed on result/runId only: runId restarts the replay even
    // when the same result object is shown again, and speed is read via a ref.
  }, [result, runId]);

  const cellAt = (e: React.PointerEvent<HTMLCanvasElement>): Point | null => {
    const rect = e.currentTarget.getBoundingClientRect();
    const cell = cellRef.current;
    const x = Math.floor((e.clientX - rect.left) / cell);
    const y = Math.floor((e.clientY - rect.top) / cell);
    return grid.inBounds(x, y) ? [x, y] : null;
  };

  const moveMarker = (which: "start" | "end", to: Point) => {
    const ctx = context();
    const from = which === "start" ? grid.start : grid.end;
    if (!ctx || !grid.moveMarker(which, to[0], to[1])) return;
    redrawAround(ctx, from);
    redrawAround(ctx, to);
    onEdit?.("marker");
  };

  const paint = (from: Point, to: Point, value: boolean) => {
    const ctx = context();
    if (!ctx) return;
    let changed = false;
    for (const [x, y] of lineCells(from, to)) {
      if (grid.setWall(x, y, value)) {
        drawCell(ctx, x, y);
        changed = true;
      }
    }
    if (changed) onEdit?.("walls");
  };

  const onPointerDown = (e: React.PointerEvent<HTMLCanvasElement>) => {
    if (readOnly || e.button !== 0) return;
    const p = cellAt(e);
    if (!p) return;
    e.currentTarget.setPointerCapture(e.pointerId);
    if (samePoint(p, grid.start) || samePoint(p, grid.end)) {
      dragRef.current = { kind: "marker", which: samePoint(p, grid.start) ? "start" : "end" };
      setDraggingMarker(true);
    } else if (drawMode === "wall") {
      const value = !grid.isWall(p[0], p[1]);
      dragRef.current = { kind: "paint", value, last: p };
      paint(p, p, value);
    } else {
      dragRef.current = { kind: "marker", which: drawMode };
      setDraggingMarker(true);
      moveMarker(drawMode, p);
    }
  };

  const onPointerMove = (e: React.PointerEvent<HTMLCanvasElement>) => {
    if (readOnly) return;
    const p = cellAt(e);
    const drag = dragRef.current;
    if (!drag) {
      setHoverMarker(p !== null && grid.isMarker(p[0], p[1]));
      return;
    }
    if (!p) return;
    if (drag.kind === "marker") moveMarker(drag.which, p);
    else if (!samePoint(p, drag.last)) {
      paint(drag.last, p, drag.value);
      drag.last = p;
    }
  };

  const endDrag = () => {
    dragRef.current = null;
    setDraggingMarker(false);
  };

  const cursor = readOnly ? "default" : draggingMarker ? "grabbing" : hoverMarker ? "grab" : "crosshair";

  return (
    <div ref={wrapRef} className="canvas-wrap">
      <canvas
        ref={canvasRef}
        className="grid-canvas"
        style={{ cursor }}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onContextMenu={(e) => e.preventDefault()}
        role="img"
        aria-label={
          label ??
          `Grid ${grid.width} by ${grid.height}. Drag to draw walls; drag the green and pink markers to move start and end.`
        }
      />
    </div>
  );
}
