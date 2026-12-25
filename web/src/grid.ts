import type { AlgorithmId, GridDto, Point, SolveRequest } from "./api";

/**
 * Mutable grid owned by the UI. Kept outside React state so that drag-painting
 * hundreds of cells does not re-render the component tree; callers bump a
 * version counter instead.
 */
export class GridModel {
  readonly width: number;
  readonly height: number;
  readonly walls: Uint8Array;
  start: Point;
  end: Point;

  constructor(width: number, height: number, start?: Point, end?: Point) {
    this.width = width;
    this.height = height;
    this.walls = new Uint8Array(width * height);
    const midY = Math.floor(height / 2);
    const inset = Math.min(4, Math.floor((width - 1) / 3));
    this.start = start ?? [inset, midY];
    this.end = end ?? [width - 1 - inset, midY];
  }

  static fromDto(dto: GridDto): GridModel {
    // Mazes without markers get sensible defaults so the grid is always runnable.
    const grid = new GridModel(dto.width, dto.height);
    for (const [x, y] of dto.walls) grid.walls[grid.index(x, y)] = 1;
    if (dto.start) grid.start = dto.start;
    if (dto.end) grid.end = dto.end;
    if (samePoint(grid.start, grid.end)) grid.end = grid.fallbackEnd();
    grid.walls[grid.index(...grid.start)] = 0;
    grid.walls[grid.index(...grid.end)] = 0;
    return grid;
  }

  index(x: number, y: number): number {
    return y * this.width + x;
  }

  inBounds(x: number, y: number): boolean {
    return x >= 0 && y >= 0 && x < this.width && y < this.height;
  }

  isWall(x: number, y: number): boolean {
    return this.walls[this.index(x, y)] === 1;
  }

  isMarker(x: number, y: number): boolean {
    return samePoint(this.start, [x, y]) || samePoint(this.end, [x, y]);
  }

  /** Sets a wall; markers are never overwritten. Returns true if the cell changed. */
  setWall(x: number, y: number, wall: boolean): boolean {
    if (!this.inBounds(x, y) || this.isMarker(x, y)) return false;
    const i = this.index(x, y);
    const value = wall ? 1 : 0;
    if (this.walls[i] === value) return false;
    this.walls[i] = value;
    return true;
  }

  /** Moves a marker, clearing any wall under it. Returns true if it moved. */
  moveMarker(which: "start" | "end", x: number, y: number): boolean {
    if (!this.inBounds(x, y)) return false;
    const other = which === "start" ? this.end : this.start;
    const current = which === "start" ? this.start : this.end;
    if (samePoint(other, [x, y]) || samePoint(current, [x, y])) return false;
    this.walls[this.index(x, y)] = 0;
    if (which === "start") this.start = [x, y];
    else this.end = [x, y];
    return true;
  }

  clearWalls(): void {
    this.walls.fill(0);
  }

  toSolveRequest(algorithm: AlgorithmId): SolveRequest {
    return { algorithm, ...this.toGridRequest() };
  }

  /** The grid part of a solve/compare request body. */
  toGridRequest(): Omit<SolveRequest, "algorithm"> {
    const walls: Point[] = [];
    for (let y = 0; y < this.height; y++) {
      for (let x = 0; x < this.width; x++) {
        if (this.walls[this.index(x, y)] === 1) walls.push([x, y]);
      }
    }
    return { width: this.width, height: this.height, walls, start: this.start, end: this.end };
  }

  private fallbackEnd(): Point {
    for (let i = this.walls.length - 1; i >= 0; i--) {
      const p: Point = [i % this.width, Math.floor(i / this.width)];
      if (!samePoint(p, this.start)) return p;
    }
    return [0, 0];
  }
}

export function samePoint(a: Point, b: Point): boolean {
  return a[0] === b[0] && a[1] === b[1];
}

/** Cells on the straight line from a to b (Bresenham), so fast drags leave no gaps. */
export function lineCells(a: Point, b: Point): Point[] {
  const cells: Point[] = [];
  let [x0, y0] = a;
  const [x1, y1] = b;
  const dx = Math.abs(x1 - x0);
  const dy = -Math.abs(y1 - y0);
  const sx = x0 < x1 ? 1 : -1;
  const sy = y0 < y1 ? 1 : -1;
  let err = dx + dy;
  for (;;) {
    cells.push([x0, y0]);
    if (x0 === x1 && y0 === y1) break;
    const e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
  return cells;
}
