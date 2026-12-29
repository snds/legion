import { defineConfig } from 'vite';
import { resolve } from 'path';
// Own page, own build. Uses the repo root's node_modules.
export default defineConfig({ root: __dirname, base: './', server: { port: 5185, fs: { allow: [resolve(__dirname, '../..')] } }, build: { target: 'es2022', outDir: 'dist', emptyOutDir: true } });
