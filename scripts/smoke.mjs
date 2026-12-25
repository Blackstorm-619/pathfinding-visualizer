#!/usr/bin/env node
// End-to-end smoke test: starts pathd on a free port, exercises the API,
// shuts pathd down, then builds the web frontend.
//
//   node scripts/smoke.mjs [--pathd <binary>] [--port <n>] [--skip-web]
//
// --port defaults to 0, which lets the OS choose a free port (pathd prints the
// one it bound), so a busy 8080 never matters. PATHD_BIN / PATHD_PORT env vars
// work too. Exit code 0 means every check passed.

import { spawn } from "node:child_process";
import { existsSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const IS_WINDOWS = process.platform === "win32";
const STARTUP_TIMEOUT_MS = 10_000;
const REQUEST_TIMEOUT_MS = 5_000;
const SHUTDOWN_TIMEOUT_MS = 5_000;

// ---------------------------------------------------------------- options

function parseArgs(argv) {
  const opts = { pathd: process.env.PATHD_BIN, port: process.env.PATHD_PORT ?? "0", skipWeb: false };
  for (let i = 0; i < argv.length; i++) {
    const arg = argv[i];
    const value = () => {
      if (i + 1 >= argv.length) fail(`${arg} needs a value`);
      return argv[++i];
    };
    if (arg === "--pathd") opts.pathd = value();
    else if (arg === "--port") opts.port = value();
    else if (arg === "--skip-web") opts.skipWeb = true;
    else if (arg === "--help" || arg === "-h") {
      console.log("Usage: node scripts/smoke.mjs [--pathd <binary>] [--port <n>] [--skip-web]");
      process.exit(0);
    } else fail(`Unknown argument: ${arg}`);
  }
  if (!/^\d+$/.test(opts.port) || Number(opts.port) > 65535) fail(`Invalid port: ${opts.port}`);
  return opts;
}

function findPathd(explicit) {
  if (explicit) {
    const p = resolve(explicit);
    if (!existsSync(p)) fail(`pathd binary not found: ${p}`);
    return p;
  }
  const exe = IS_WINDOWS ? "pathd.exe" : "pathd";
  for (const preset of ["ci", "release", "debug"]) {
    const p = join(ROOT, "build", preset, "server", exe);
    if (existsSync(p)) return p;
  }
  fail("pathd binary not found under build/{ci,release,debug}/server; build it first or pass --pathd");
}

// ---------------------------------------------------------------- reporting

const results = [];
function check(name, ok, detail = "") {
  results.push({ name, ok });
  console.log(`  ${ok ? "PASS" : "FAIL"}  ${name}${detail ? `  (${detail})` : ""}`);
}
function fail(message) {
  console.error(`smoke: ${message}`);
  process.exit(2);
}

// ---------------------------------------------------------------- pathd process

function startPathd(binary, port) {
  const child = spawn(binary, ["--host", "127.0.0.1", "--port", port, "--mazes-dir", join(ROOT, "mazes"), "--quiet"], {
    stdio: ["ignore", "pipe", "pipe"],
  });
  let stdout = "";
  let stderr = "";
  child.stdout.on("data", (d) => (stdout += d));
  child.stderr.on("data", (d) => (stderr += d));
  const exited = new Promise((res) => child.on("exit", (code, signal) => res({ code, signal })));

  const ready = new Promise((res, rej) => {
    const timer = setTimeout(() => rej(new Error(`pathd did not report a port within ${STARTUP_TIMEOUT_MS} ms`)), STARTUP_TIMEOUT_MS);
    child.stdout.on("data", () => {
      const m = stdout.match(/listening on (http:\/\/[\d.]+:\d+)/);
      if (m) {
        clearTimeout(timer);
        res(m[1]);
      }
    });
    child.on("error", (e) => {
      clearTimeout(timer);
      rej(e);
    });
    exited.then(({ code }) => {
      clearTimeout(timer);
      rej(new Error(`pathd exited during startup (code ${code}): ${stderr.trim() || stdout.trim()}`));
    });
  });

  return { child, ready, exited, output: () => ({ stdout, stderr }) };
}

async function stopPathd(proc) {
  if (proc.child.exitCode !== null) return { graceful: false, detail: "already exited" };
  // Windows has no SIGTERM: Node terminates the process outright there.
  proc.child.kill("SIGTERM");
  const timeout = new Promise((res) => setTimeout(() => res(null), SHUTDOWN_TIMEOUT_MS));
  const result = await Promise.race([proc.exited, timeout]);
  if (!result) {
    proc.child.kill("SIGKILL");
    return { graceful: false, detail: `no exit within ${SHUTDOWN_TIMEOUT_MS} ms, killed` };
  }
  if (IS_WINDOWS) return { graceful: true, forced: true, detail: "terminated (no SIGTERM on Windows)" };
  const stopped = proc.output().stdout.includes("pathd stopped.");
  return { graceful: result.code === 0 && stopped, detail: `exit code ${result.code}${stopped ? ", printed 'pathd stopped.'" : ""}` };
}

// ---------------------------------------------------------------- HTTP helpers

async function request(base, method, path, body, { contentType = "application/json" } = {}) {
  const init = { method, signal: AbortSignal.timeout(REQUEST_TIMEOUT_MS), headers: {} };
  if (body !== undefined) {
    init.body = typeof body === "string" ? body : JSON.stringify(body);
    if (contentType) init.headers["Content-Type"] = contentType;
  }
  const res = await fetch(base + path, init);
  const text = await res.text();
  let json = null;
  try {
    json = text ? JSON.parse(text) : null;
  } catch {
    /* leave null; checks report it */
  }
  return { status: res.status, json };
}

// Each check is isolated so one failure doesn't hide the rest.
async function step(name, fn) {
  try {
    await fn();
  } catch (err) {
    check(name, false, err instanceof Error ? err.message : String(err));
  }
}

async function apiChecks(base) {
  await step("GET /api/health", async () => {
    const r = await request(base, "GET", "/api/health");
    check("GET /api/health", r.status === 200 && r.json?.status === "ok" && r.json?.service === "pathd", `${r.status} ${JSON.stringify(r.json)}`);
  });

  await step("GET /api/algorithms", async () => {
    const r = await request(base, "GET", "/api/algorithms");
    const ids = Array.isArray(r.json) ? r.json.map((a) => a.id).join(",") : "";
    check("GET /api/algorithms lists 4 algorithms", r.status === 200 && ids === "dijkstra,astar,bfs,dfs", ids);
  });

  await step("POST /api/solve", async () => {
    const open = await request(base, "POST", "/api/solve", { algorithm: "bfs", width: 5, height: 5, walls: [], start: [0, 0], end: [4, 4] });
    check("POST /api/solve on open 5x5 finds 8-step path", open.status === 200 && open.json?.found === true && open.json?.stats?.pathLength === 8,
      `${open.status} found=${open.json?.found} length=${open.json?.stats?.pathLength}`);

    const walls = [0, 1, 2, 3, 4].map((y) => [2, y]);
    const blocked = await request(base, "POST", "/api/solve", { algorithm: "astar", width: 5, height: 5, walls, start: [0, 0], end: [4, 4] });
    check("POST /api/solve behind a wall reports found=false", blocked.status === 200 && blocked.json?.found === false && blocked.json?.path?.length === 0,
      `${blocked.status} found=${blocked.json?.found}`);
  });

  await step("POST /api/compare", async () => {
    const maze = await request(base, "GET", "/api/mazes/maze1");
    if (maze.status !== 200) throw new Error(`GET /api/mazes/maze1 -> ${maze.status}`);
    const { width, height, walls, start, end } = maze.json;
    const r = await request(base, "POST", "/api/compare", { width, height, walls, start, end });
    const got = Object.fromEntries((r.json?.results ?? []).map((x) => [x.algorithm, [x.stats.pathLength, x.stats.visitedCount]]));
    // Same values the C++ unit tests pin for mazes/maze1.txt.
    const expected = { dijkstra: [160, 7894], astar: [160, 245], bfs: [160, 7894], dfs: [4086, 4101] };
    const ok = r.status === 200 && Object.entries(expected).every(([k, v]) => got[k]?.[0] === v[0] && got[k]?.[1] === v[1]);
    check("POST /api/compare on maze1 matches pinned results", ok, JSON.stringify(got));
  });

  await step("POST /api/maze/generate", async () => {
    const gen = await request(base, "POST", "/api/maze/generate", { width: 7, height: 5, seed: 1, loops: 0 });
    const again = await request(base, "POST", "/api/maze/generate", { width: 7, height: 5, seed: 1, loops: 0 });
    const same = JSON.stringify(gen.json?.walls) === JSON.stringify(again.json?.walls);
    // 12 walls matches the pinned 7x5 seed-1 layout in tests/test_generator.cpp.
    check("POST /api/maze/generate is deterministic per seed", gen.status === 200 && same && gen.json?.walls?.length === 12, `${gen.status} walls=${gen.json?.walls?.length}`);
  });

  await step("error handling", async () => {
    const bad = await request(base, "POST", "/api/solve", { algorithm: "nope", width: 5, height: 5, start: [0, 0], end: [4, 4] });
    check("unknown algorithm -> 400 JSON error", bad.status === 400 && typeof bad.json?.error === "string", `${bad.status} ${bad.json?.error ?? ""}`);
    const noType = await request(base, "POST", "/api/solve", "{}", { contentType: "text/plain" });
    check("non-JSON content type -> 415", noType.status === 415, String(noType.status));
    const missing = await request(base, "GET", "/api/nope");
    check("unknown route -> 404 JSON error", missing.status === 404 && typeof missing.json?.error === "string", String(missing.status));
  });
}

// ---------------------------------------------------------------- web build

function run(command, args, cwd) {
  return new Promise((res) => {
    // npm is a .cmd shim on Windows, which needs a shell to launch. With a shell,
    // pass one command string (args here are constants, so nothing to escape).
    const child = IS_WINDOWS
      ? spawn([command, ...args].join(" "), { cwd, shell: true, stdio: ["ignore", "pipe", "pipe"] })
      : spawn(command, args, { cwd, stdio: ["ignore", "pipe", "pipe"] });
    let out = "";
    child.stdout.on("data", (d) => (out += d));
    child.stderr.on("data", (d) => (out += d));
    child.on("exit", (code) => res({ code, out }));
    child.on("error", (e) => res({ code: -1, out: String(e) }));
  });
}

async function webBuild() {
  const web = join(ROOT, "web");
  if (!existsSync(join(web, "node_modules"))) {
    const ci = await run("npm", ["ci", "--no-audit", "--no-fund"], web);
    check("npm ci (web)", ci.code === 0, ci.code === 0 ? "" : ci.out.trim().split("\n").slice(-5).join(" | "));
    if (ci.code !== 0) return;
  }
  const build = await run("npm", ["run", "build"], web);
  // Strip ANSI colours before scanning for warnings.
  const plain = build.out.replace(/\x1b\[[0-9;]*m/g, "");
  const warnings = plain.split("\n").filter((l) => /\bwarn(ing)?s?\b|\(!\)|\berror\b/i.test(l));
  check("npm run build (tsc + vite) with 0 errors/warnings", build.code === 0 && warnings.length === 0,
    build.code !== 0 ? plain.trim().split("\n").slice(-8).join(" | ") : warnings.join(" | ") || plain.match(/built in [\d.]+\s*m?s/)?.[0] || "");
}

// ---------------------------------------------------------------- main

const opts = parseArgs(process.argv.slice(2));
const binary = findPathd(opts.pathd);
const started = performance.now();
console.log(`smoke: pathd = ${binary}`);

const proc = startPathd(binary, opts.port);
let base = null;
try {
  base = await proc.ready;
} catch (err) {
  check("start pathd", false, err instanceof Error ? err.message : String(err));
  // A startup timeout can leave pathd running; never orphan it (no-op if it already exited).
  await stopPathd(proc);
}
if (base) {
  try {
    console.log(`smoke: pathd listening on ${base}${opts.port === "0" ? " (OS-assigned port)" : ""}`);
    await apiChecks(base);
  } finally {
    const stop = await stopPathd(proc);
    check("pathd shuts down cleanly", stop.graceful, stop.detail);
  }
}

if (opts.skipWeb) console.log("smoke: skipping web build (--skip-web)");
else {
  console.log("smoke: building web/");
  await webBuild();
}

const failed = results.filter((r) => !r.ok).length;
const seconds = ((performance.now() - started) / 1000).toFixed(1);
console.log(`\nsmoke: ${results.length - failed}/${results.length} checks passed in ${seconds}s`);
process.exit(failed === 0 ? 0 : 1);
