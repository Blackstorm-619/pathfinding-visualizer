import { defineConfig, loadEnv } from "vite";
import react from "@vitejs/plugin-react";

// In dev and preview, requests to /api are proxied to pathd so the browser
// talks to a single origin. Override the target with PATHD_URL, or bypass the
// proxy entirely by setting VITE_API_URL (see .env.example).
export default defineConfig(({ mode }) => {
  const env = loadEnv(mode, process.cwd(), "");
  const target = env.PATHD_URL || "http://127.0.0.1:8080";
  const proxy = { "/api": { target, changeOrigin: true } };
  return {
    plugins: [react()],
    server: { port: 5173, strictPort: true, proxy },
    preview: { port: 4173, proxy },
  };
});
