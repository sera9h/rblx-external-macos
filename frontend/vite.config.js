// @limnixz
import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import process from "node:process";
import tailwindcss from '@tailwindcss/vite'
import { execSync } from "node:child_process";
const host = process.env.TAURI_DEV_HOST;

let commit = "";
try {
  commit = execSync("git rev-parse --short=7 HEAD", { cwd: import.meta.dirname }).toString().trim();
} catch {
  commit = "";
}

export default defineConfig(() => ({
  plugins: [react(), tailwindcss()],
  define: {
    __SERAPH_COMMIT__: JSON.stringify(commit),
  },
  clearScreen: false,
  server: {
    port: 1421,
    strictPort: true,
    host: host || "127.0.0.1",
    hmr: host
      ? {
          protocol: "ws",
          host,
          port: 1421,
        }
      : undefined,
    watch: {
      ignored: ["**/src-tauri/**"],
    },
  },
}));
