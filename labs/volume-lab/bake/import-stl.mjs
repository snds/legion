#!/usr/bin/env node
// Turn a closed STL mesh into a small signed-distance grid that a recipe can use as a shape.
//   node import-stl.mjs <in.stl> <out.sdf> [--cells 176] [--margin 4] [--range 6] [--axes x,z,-y] [--credit "..."]
//
// --axes says which mesh axis becomes the baker's right, up, and toward-the-viewer axis.
// Distances are negative inside. One byte each, clamped to +/- range (mesh units).
import { readFileSync, writeFileSync } from 'node:fs';
import { deflateSync } from 'node:zlib';
import { toPlanes } from '../src/format.mjs';

const args = process.argv.slice(2), opt = (k, d) => { const i = args.indexOf(k); return i < 0 ? d : args.splice(i, 2)[1]; };
const cells = Number(opt('--cells', 176)), margin = Number(opt('--margin', 4)), range = Number(opt('--range', 6));
const axes = opt('--axes', 'x,z,-y').split(',').map((a) => ({ i: 'xyz'.indexOf(a.at(-1)), s: a[0] === '-' ? -1 : 1 }));
const credit = opt('--credit', '');
const [src, dst] = args;
if (!src || !dst) throw new Error('usage: import-stl.mjs <in.stl> <out.sdf>');

const b = readFileSync(src), dv = new DataView(b.buffer, b.byteOffset, b.byteLength), nt = dv.getUint32(80, true);
if (b.length !== 84 + nt * 50) throw new Error('Not a binary STL');
const tri = new Float32Array(nt * 9), lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity];
for (let t = 0; t < nt; t++) for (let v = 0; v < 3; v++) for (let a = 0; a < 3; a++) {
  const x = axes[a].s * dv.getFloat32(84 + t * 50 + 12 + v * 12 + axes[a].i * 4, true);
  tri[t * 9 + v * 3 + a] = x; if (x < lo[a]) lo[a] = x; if (x > hi[a]) hi[a] = x;
}
const cell = Math.max(...hi.map((h, a) => h - lo[a] + 2 * margin)) / cells;
const n = hi.map((h, a) => Math.ceil((h - lo[a] + 2 * margin) / cell / 4) * 4);
const org = hi.map((h, a) => (h + lo[a]) / 2 - n[a] * cell / 2);

// Inside test on a grid twice as fine: shoot a line up each column and count signed crossings.
const F = 2, f = cell / F, [nx, ny, nz] = n.map((v) => v * F);
const cols = new Map();
for (let t = 0; t < nt; t++) {
  const o = t * 9, ax = tri[o], ay = tri[o + 1], az = tri[o + 2], bx = tri[o + 3], by = tri[o + 4], bz = tri[o + 5], cx = tri[o + 6], cy = tri[o + 7], cz = tri[o + 8];
  const area = (bx - ax) * (cz - az) - (bz - az) * (cx - ax);
  if (area === 0) continue;
  // A hair of offset keeps columns off mesh edges and points.
  const X = (i) => org[0] + (i + 0.5) * f + 1.37e-5, Z = (k) => org[2] + (k + 0.5) * f + 2.11e-5;
  const i0 = Math.ceil((Math.min(ax, bx, cx) - org[0]) / f - 0.51), i1 = Math.floor((Math.max(ax, bx, cx) - org[0]) / f - 0.49);
  const k0 = Math.ceil((Math.min(az, bz, cz) - org[2]) / f - 0.51), k1 = Math.floor((Math.max(az, bz, cz) - org[2]) / f - 0.49);
  for (let k = k0; k <= k1; k++) for (let i = i0; i <= i1; i++) {
    const x = X(i), z = Z(k);
    const u = ((bx - x) * (cz - z) - (bz - z) * (cx - x)) / area, v = ((cx - x) * (az - z) - (cz - z) * (ax - x)) / area, w = 1 - u - v;
    if (u < 0 || v < 0 || w < 0) continue;
    const key = k * nx + i; let c = cols.get(key); if (!c) cols.set(key, c = []);
    c.push([u * ay + v * by + w * cy, area > 0 ? 1 : -1]);
  }
}
const inside = new Uint8Array(nx * ny * nz); let filled = 0, open = 0;
for (const [key, c] of cols) {
  c.sort((p, q) => p[0] - q[0]);
  const i = key % nx, k = (key - i) / nx; let wind = 0;
  for (let q = 0; q < c.length; q++) {
    wind += c[q][1];
    if (wind === 0 || q === c.length - 1) continue;
    const j0 = Math.max(0, Math.ceil((c[q][0] - org[1]) / f - 0.5)), j1 = Math.min(ny - 1, Math.floor((c[q + 1][0] - org[1]) / f - 0.5));
    for (let j = j0; j <= j1; j++) { inside[(k * ny + j) * nx + i] = 1; filled++; }
  }
  if (wind !== 0) open++;
}

// Exact distance to the nearest cell of the other kind (Felzenszwalb and Huttenlocher 2012).
function edt(want) {
  const N = nx * ny * nz, d = new Float32Array(N), m = Math.max(nx, ny, nz);
  for (let i = 0; i < N; i++) d[i] = inside[i] === want ? 0 : 1e12;
  const g = new Float64Array(m), v = new Int32Array(m), z = new Float64Array(m + 1);
  const line = (o, step, len) => {
    for (let q = 0; q < len; q++) g[q] = d[o + q * step];
    let k = 0; v[0] = 0; z[0] = -Infinity; z[1] = Infinity;
    for (let q = 1; q < len; q++) {
      let s;
      do { const p = v[k]; s = (g[q] + q * q - g[p] - p * p) / (2 * q - 2 * p); } while (s <= z[k] && --k >= 0);
      v[++k] = q; z[k] = s; z[k + 1] = Infinity;
    }
    k = 0;
    for (let q = 0; q < len; q++) { while (z[k + 1] < q) k++; d[o + q * step] = (q - v[k]) ** 2 + g[v[k]]; }
  };
  for (let k = 0; k < nz; k++) for (let j = 0; j < ny; j++) line((k * ny + j) * nx, 1, nx);
  for (let k = 0; k < nz; k++) for (let i = 0; i < nx; i++) line(k * ny * nx + i, nx, ny);
  for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++) line(j * nx + i, nx * ny, nz);
  return d;
}
const toIn = edt(1), toOut = edt(0), out = new Uint8Array(n[0] * n[1] * n[2]);
for (let k = 0; k < n[2]; k++) for (let j = 0; j < n[1]; j++) for (let i = 0; i < n[0]; i++) {
  let s = 0;
  for (let c = 0; c < 8; c++) {
    const o = (((k * F + (c >> 2)) * ny) + j * F + ((c >> 1) & 1)) * nx + i * F + (c & 1);
    s += inside[o] ? 0.5 - Math.sqrt(toOut[o]) : Math.sqrt(toIn[o]) - 0.5;
  }
  out[(k * n[1] + j) * n[0] + i] = Math.max(0, Math.min(255, Math.round((s / 8 * f / range * 0.5 + 0.5) * 255)));
}
const head = Buffer.from(JSON.stringify({ grid: n, origin: org, cell, range, bounds: [lo, hi], triangles: nt, credit }));
const len = Buffer.alloc(4); len.writeUInt32LE(head.length);
const body = deflateSync(toPlanes(out, 1, n[0]), { level: 9 });
writeFileSync(dst, Buffer.concat([len, head, body]));
console.log(JSON.stringify({ grid: n, cell, bounds: [lo, hi], insideVolume: filled * f ** 3, openColumns: open, bytes: 4 + head.length + body.length }, null, 1));
