/** Typed client for the pathd HTTP API. */

export type Point = [x: number, y: number];
export type AlgorithmId = "dijkstra" | "astar" | "bfs" | "dfs";

export interface AlgorithmInfo {
  id: AlgorithmId;
  name: string;
  optimal: boolean;
  description: string;
}

export interface GridDto {
  width: number;
  height: number;
  walls: Point[];
  start: Point | null;
  end: Point | null;
}

export interface MazeDto extends GridDto {
  name: string;
}

export interface GeneratedMazeDto extends GridDto {
  seed: number;
  loops: number;
}

export interface MazeSummary {
  name: string;
  width: number;
  height: number;
}

export interface SearchStats {
  visitedCount: number;
  pathLength: number;
  elapsedMs: number;
}

export interface SolveResult {
  algorithm: AlgorithmId;
  found: boolean;
  visited: Point[];
  path: Point[];
  stats: SearchStats;
}

export interface SolveRequest {
  algorithm: AlgorithmId;
  width: number;
  height: number;
  walls: Point[];
  start: Point;
  end: Point;
}

/** Error carrying pathd's JSON `error` message (or a network failure description). */
export class ApiError extends Error {
  readonly status: number;

  constructor(status: number, message: string) {
    super(message);
    this.name = "ApiError";
    this.status = status;
  }
}

const UNREACHABLE = "Cannot reach the pathd server. Is it running (and is the proxy target / VITE_API_URL correct)?";

// Empty base means same-origin "/api/..." requests, served by the Vite proxy.
const BASE_URL = (import.meta.env.VITE_API_URL ?? "").replace(/\/+$/, "");

async function request<T>(path: string, init?: RequestInit): Promise<T> {
  let response: Response;
  try {
    response = await fetch(`${BASE_URL}${path}`, init);
  } catch (err) {
    if (err instanceof DOMException && err.name === "AbortError") throw err;
    throw new ApiError(0, UNREACHABLE);
  }

  const text = await response.text();
  // The dev/preview proxy answers 502-504 with a non-JSON body when pathd is down.
  const isGatewayError = response.status >= 502 && response.status <= 504;
  let body: unknown = null;
  if (text) {
    try {
      body = JSON.parse(text);
    } catch {
      if (isGatewayError) throw new ApiError(response.status, UNREACHABLE);
      throw new ApiError(response.status, `Unexpected non-JSON response (HTTP ${response.status})`);
    }
  }

  if (!response.ok) {
    const message =
      body && typeof body === "object" && "error" in body && typeof body.error === "string"
        ? body.error
        : isGatewayError
          ? UNREACHABLE
          : `Request failed (HTTP ${response.status})`;
    throw new ApiError(response.status, message);
  }
  return body as T;
}

function post<T>(path: string, payload: unknown, signal?: AbortSignal): Promise<T> {
  return request<T>(path, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(payload),
    signal,
  });
}

export const api = {
  algorithms: () => request<AlgorithmInfo[]>("/api/algorithms"),
  mazes: () => request<{ mazes: MazeSummary[] }>("/api/mazes").then((r) => r.mazes),
  maze: (name: string) => request<MazeDto>(`/api/mazes/${encodeURIComponent(name)}`),
  generate: (width: number, height: number, loops: number, seed?: number) =>
    post<GeneratedMazeDto>("/api/maze/generate", { width, height, loops, seed }),
  solve: (req: SolveRequest, signal?: AbortSignal) => post<SolveResult>("/api/solve", req, signal),
  /** Runs every algorithm on the same grid; `algorithm` in the request is ignored by pathd. */
  compare: (req: Omit<SolveRequest, "algorithm">, signal?: AbortSignal) =>
    post<{ results: SolveResult[] }>("/api/compare", req, signal).then((r) => r.results),
};
