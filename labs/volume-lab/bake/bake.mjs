#!/usr/bin/env node
// Bake gas objects to .gvol files.
//   node labs/volume-lab/bake/bake.mjs [id ...|all] [--size 192] [--out dir]
import { Worker } from 'node:worker_threads';
import { availableParallelism } from 'node:os';
import { mkdirSync, writeFileSync } from 'node:fs';
import { deflateSync } from 'node:zlib';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { RECIPE_IDS, loadRecipe } from './recipes/index.mjs';
import { codeMax } from './passes.mjs';
import { encodeByte, pack } from '../src/format.mjs';

const here = dirname(fileURLToPath(import.meta.url));

async function run(workers, pass, slices, arg) {
  let next = 0, left = slices;
  await new Promise((ok, fail) => {
    for (const w of workers) {
      const feed = () => { if (next < slices) w.postMessage({ pass, z: next++, arg }); };
      w.removeAllListeners();
      w.on('error', fail);
      w.on('message', () => { if (--left === 0) ok(); else feed(); });
      feed();
    }
  });
}

export async function bake(id, { size: asked, threads = availableParallelism() } = {}) {
  const t0 = performance.now(), r = await loadRecipe(id), size = asked ?? r.size ?? 160;
  const longest = Math.max(...r.half);
  const dims = (n) => r.half.map((h) => Math.max(8, Math.round((h / longest) * n / 4) * 4));
  const grid = dims(size), lightGrid = dims(Math.round(size * 0.4));
  const n = grid[0] * grid[1] * grid[2], ln = lightGrid[0] * lightGrid[1] * lightGrid[2];
  const buf = (k) => new SharedArrayBuffer(k * 4);
  const buffers = { gas: buf(n), dust: buf(n), emit: buf(n * 3), light: buf(ln * 3) };
  const workers = Array.from({ length: Math.max(1, threads) }, () => new Worker(new URL('./worker.mjs', import.meta.url), { workerData: { id, grid, lightGrid, buffers } }));
  try {
    await run(workers, 'fillFields', grid[2]);
    for (let s = 0; s < r.lights.length; s++) {
      await run(workers, 'traceLight', grid[2], s);
      await run(workers, 'coarseLight', lightGrid[2], s);
    }
  } finally { await Promise.all(workers.map((w) => w.terminate())); }

  const emit = new Float32Array(buffers.emit), dust = new Float32Array(buffers.dust), light = new Float32Array(buffers.light);
  // Exposure: put the bright gas of every object near 1, so one viewer setting suits them all.
  const emitMax = [0, 1, 2].map((c) => codeMax(emit, 3, c)), dustMax = codeMax(dust), lightMax = codeMax(light);
  const main = new Uint8Array(n * 4), lb = new Uint8Array(ln * 3);
  for (let i = 0; i < n; i++) {
    for (let c = 0; c < 3; c++) main[i * 4 + c] = encodeByte(emit[i * 3 + c], emitMax[c]);
    main[i * 4 + 3] = encodeByte(dust[i], dustMax);
  }
  for (let i = 0; i < ln * 3; i++) lb[i] = encodeByte(light[i], lightMax);
  const header = {
    id, name: r.name, kind: r.kind, note: r.note, credit: r.credit ?? null, half: r.half, sizePc: r.sizePc,
    renderer: 'baked-gas',
    settings: { palettes: r.palettes, look: r.look, lights: r.lights.map(({ pos, color, show, size }) => ({ pos, color, show: show ?? true, size: size ?? 1 })) },
  };
  const channel = (name, role, max) => ({ name, role, code: 'log', max });
  const grids = [
    { name: 'main', size: grid, data: main, channels: [...r.emitters.map((e, c) => channel(e, 'emission', emitMax[c])), channel('dust', 'extinction', dustMax)] },
    { name: 'light', size: lightGrid, data: lb, channels: ['red', 'green', 'blue'].map((c) => channel(c, 'starlight', lightMax)) },
  ];
  return { header, grids, bytes: pack(header, grids, (b) => deflateSync(b, { level: 9 })), ms: performance.now() - t0 };
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2), opt = (k, d) => { const i = args.indexOf(k); return i < 0 ? d : args.splice(i, 2)[1]; };
  const asked = opt('--size'), size = asked === undefined ? undefined : Number(asked), out = resolve(opt('--out', join(here, '../public/volumes')));
  if (size !== undefined && (!Number.isInteger(size) || size < 16 || size > 512)) throw new Error('--size must be a whole number from 16 to 512');
  const ids = !args.length || args.includes('all') ? RECIPE_IDS : args;
  mkdirSync(out, { recursive: true });
  const index = [];
  for (const id of ids) {
    const b = await bake(id, { size });
    writeFileSync(join(out, `${id}.gvol`), b.bytes);
    index.push({ id, name: b.header.name, kind: b.header.kind });
    const [main, light] = b.grids;
    console.log(`${id.padEnd(18)} ${main.size.join('x').padEnd(12)} ${(b.bytes.length / 1e6).toFixed(2)} MB  ${(b.ms / 1000).toFixed(1)} s  max ${main.channels.map((c) => `${c.name} ${c.max.toPrecision(3)}`).join(', ')}, light ${light.channels[0].max.toPrecision(3)}`);
  }
  if (ids.length === RECIPE_IDS.length) writeFileSync(join(out, 'index.json'), JSON.stringify(index, null, 1));
}
