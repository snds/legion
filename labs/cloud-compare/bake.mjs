// Bakes three Cloud Lab cloud families to plain 3D grids that Unreal can load.
//   node labs/cloud-compare/bake.mjs <cloud-lab checkout> <output folder> [seed]
//
// Shape recipes and carving noise come from Cloud Lab by Lovis Odin (MIT, see LICENSE-cloud-lab.txt).
// The recipes run from the checkout. structure() below is Cloud Lab's engine/volume.glsl rewritten for
// the CPU, so the bake needs no GPU. Only the three families under test are ported.
//
// Output per family: <name>.cloud = 160 x 112 x 160 cells, two bytes each: distance to the cloud's edge
// (0.5 = edge, one unit = 1 km) and density. <name>.json = size, height, thickness. cells.dat = noise.
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { resolve, join } from 'node:path';
import { pathToFileURL } from 'node:url';

const [src, out, seedArg = '18'] = process.argv.slice(2);
if (!src || !out) { console.error('usage: node bake.mjs <cloud-lab checkout> <output folder> [seed]'); process.exit(1); }
const engine = resolve(src, 'engine'), load = (f) => import(pathToFileURL(join(engine, f)).href);
const { buildForm, grid } = await load('forms.mjs');
const { clouds, defaults } = await load('library.mjs');
const cells = readFileSync(join(engine, 'cells.dat'));
const N = 96, SIZE = [160, 112, 160], erosion = defaults.erosion;
const sat = (v) => Math.min(1, Math.max(0, v));
const smooth = (a, b, v) => { const t = sat((v - a) / (b - a)); return t * t * (3 - 2 * t); };
const mask = (d) => smooth(-0.018, 0.181, d);
const cell = (a) => a[1] * 0.64 + a[2] * 0.265 + a[3] * 0.095 - 0.485;

/** Trilinear lookup in Cloud Lab's repeating noise, the way the GPU samples it. */
function noise(x, y, z, o) {
  const px = (x + o[0]) * N - 0.5, py = (y + o[1]) * N - 0.5, pz = (z + o[2]) * N - 0.5;
  const ix = Math.floor(px), iy = Math.floor(py), iz = Math.floor(pz), fx = px - ix, fy = py - iy, fz = pz - iz;
  const w = (i) => ((i % N) + N) % N;
  const x0 = w(ix), x1 = w(ix + 1), y0 = w(iy) * N, y1 = w(iy + 1) * N, z0 = w(iz) * N * N, z1 = w(iz + 1) * N * N;
  const r = [0, 0, 0, 0];
  for (let c = 0; c < 4; c++) {
    const g = (i) => cells[i * 4 + c];
    const a = g(z0 + y0 + x0) * (1 - fx) + g(z0 + y0 + x1) * fx, b = g(z0 + y1 + x0) * (1 - fx) + g(z0 + y1 + x1) * fx;
    const d = g(z1 + y0 + x0) * (1 - fx) + g(z1 + y0 + x1) * fx, e = g(z1 + y1 + x0) * (1 - fx) + g(z1 + y1 + x1) * fx;
    r[c] = ((a * (1 - fy) + b * fy) * (1 - fz) + (d * (1 - fy) + e * fy) * fz) / 255;
  }
  return r;
}

function bake(name, seed) {
  const { span, center, kind, extinction } = clouds[name], { data, offset: o } = buildForm(name, seed);
  const [gx, gy, gz] = grid, clamp = (i, n) => Math.min(n - 1, Math.max(0, i));
  const macro = (x, y, z) => {
    const px = (x / span[0] + 0.5) * gx - 0.5, py = ((y - center) / span[1] + 0.5) * gy - 0.5, pz = (z / span[2] + 0.5) * gz - 0.5;
    const i = Math.floor(px), j = Math.floor(py), k = Math.floor(pz), fx = px - i, fy = py - j, fz = pz - k;
    const g = (a, b, c) => data[(clamp(c, gz) * gy + clamp(b, gy)) * gx + clamp(a, gx)];
    const row = (b, c) => g(i, b, c) * (1 - fx) + g(i + 1, b, c) * fx;
    const v = (row(j, k) * (1 - fy) + row(j + 1, k) * fy) * (1 - fz) + (row(j, k + 1) * (1 - fy) + row(j + 1, k + 1) * fy) * fz;
    return (v / 255 - 0.5) * 1.68;
  };
  const n3 = (x, y, z) => noise(x, y, z, o);
  const structure = (x, y, z) => {
    const base = macro(x, y, z);
    if (base < -0.61 && kind !== 2) return -0.5;
    const m = n3(x * 0.077, y * 0.077, z * 0.077);
    const a = n3(0.147 * x + 0.064 * (m[2] - 0.5), 0.147 * y + 0.064 * (m[0] - 0.5), 0.147 * z + 0.064 * (m[1] - 0.5));
    if (kind === 2) {
      const curve = 0.24 * Math.sin(0.75 * x + 0.48 * z + o[2] * 4) + 0.27 * Math.sin(z * 0.8);
      const qx = x, qy = y - (curve + 0.13 * x - 0.019 * x * x), qz = z - 0.21 * x;
      const t = n3(qx * 0.052 + 0.069 * (m[0] - 0.5), qy * 0.61 + 0.069 * (m[1] - 0.5), qz * 0.239 + 0.069 * (m[3] - 0.5));
      const f = n3(qx * 0.076 + 0.041 * (t[0] - 0.5), qy * 1.41 + 0.041 * (t[1] - 0.5), qz * 0.61 + 0.041 * (t[2] - 0.5));
      const lines = 0.48 * (t[0] - 0.5) + 0.26 * cell(t) + 0.18 * cell(f) + 0.16 * (f[0] - 0.5);
      return 0.44 * macro(qx + 0.31 * (m[2] - 0.5), qy + 0.31 * (m[0] - 0.5), qz + 0.31 * (m[1] - 0.5)) + erosion * lines - 0.131;
    }
    const b = n3(0.359 * x + 0.046 * (a[0] - 0.5), 0.359 * y + 0.046 * (a[3] - 0.5), 0.359 * z + 0.046 * (a[2] - 0.5));
    const c = n3(0.782 * x + 0.041 * (b[0] - 0.5), 0.782 * y + 0.041 * (b[1] - 0.5), 0.782 * z + 0.041 * (b[3] - 0.5));
    let d = macro(x + 0.49 * (a[0] - 0.5) + 0.28 * (m[1] - 0.5), y + 0.49 * (a[2] - 0.5) + 0.28 * (m[2] - 0.5), z + 0.49 * (a[1] - 0.5) + 0.28 * (m[0] - 0.5));
    if (kind === 1 && y > 7) {
      const ice = n3(x * 0.038 + 0.044 * (a[1] - 0.5), y * 0.58 + 0.044 * (a[0] - 0.5), z * 0.21 + 0.044 * (a[2] - 0.5));
      d += smooth(7, 8.3, y) * (0.53 * (ice[0] - 0.5) + 0.39 * cell(ice));
    }
    d += 0.58 * (m[0] - 0.5) + 0.52 * cell(a) + 0.23 * (a[0] - 0.5);
    d += erosion * (0.43 * cell(b) + 0.275 * cell(c) + 0.24 * (b[0] - 0.5) - 0.045);
    return Math.min(d, y + 0.08 + 0.14 * (m[1] - 0.5) + 0.15 * cell(b));
  };
  const [sx, sy, sz] = SIZE, bytes = new Uint8Array(sx * sy * sz * 2), wide = kind === 5;
  let n = 0;
  for (let k = 0; k < sz; k++) for (let j = 0; j < sy; j++) for (let i = 0; i < sx; i++) {
    const u = (i + 0.5) / sx, v = (j + 0.5) / sy, w = (k + 0.5) / sz;
    let f = structure((u - 0.5) * span[0], (v - 0.5) * span[1] + center, (w - 0.5) * span[2]);
    const ex = Math.abs(u - 0.5), ey = Math.abs(v - 0.5), ez = Math.abs(w - 0.5);
    f += (-0.5 - f) * smooth(0.456, 0.498, wide ? ey : Math.max(ex, ey, ez)); // Fade out before the box's walls.
    bytes[n++] = Math.round(sat(f + 0.5) * 255); bytes[n++] = Math.round(mask(f) * 255);
  }
  return { bytes, meta: { name, kind, seed, size: SIZE, spanKm: span, centerKm: center, extinctionPerKm: extinction, erosion, offset: o } };
}

mkdirSync(out, { recursive: true });
writeFileSync(join(out, 'cells.dat'), cells);
for (const name of ['stratocumulus', 'cumulonimbus', 'cirrus']) {
  const t = performance.now(), { bytes, meta } = bake(name, Number(seedArg));
  writeFileSync(join(out, `${name}.cloud`), bytes);
  writeFileSync(join(out, `${name}.json`), JSON.stringify(meta, null, 1));
  let full = 0; for (let i = 1; i < bytes.length; i += 2) full += bytes[i] > 0;
  console.log(`${name}: ${(performance.now() - t | 0)} ms, ${(200 * full / bytes.length).toFixed(1)}% of cells hold cloud`);
}
