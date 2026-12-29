// Load a .sdf shape made by import-stl.mjs. at(x, y, z) takes mesh units and returns the distance
// to the surface, negative inside.
import { readFileSync } from 'node:fs';
import { inflateSync } from 'node:zlib';
import { fromPlanes } from '../src/format.mjs';

export function loadShape(name) {
  const f = readFileSync(new URL(`../shapes/${name}.sdf`, import.meta.url)), n = f.readUInt32LE(0);
  const h = JSON.parse(f.subarray(4, 4 + n)), g = h.grid, d = fromPlanes(inflateSync(f.subarray(4 + n)), 1, g[0]);
  const get = (i, j, k) => (d[(k * g[1] + j) * g[0] + i] / 255 * 2 - 1) * h.range;
  const at = (x, y, z) => {
    let far = 0; const q = [x, y, z], b = [0, 0, 0], t = [0, 0, 0];
    for (let a = 0; a < 3; a++) {
      let c = (q[a] - h.origin[a]) / h.cell - 0.5; const m = Math.max(0, Math.min(g[a] - 1.001, c));
      far += ((c - m) * h.cell) ** 2; b[a] = Math.floor(m); t[a] = m - b[a];
    }
    const [i, j, k] = b, [u, v, w] = t, l = (p, q2, s) => p + (q2 - p) * s;
    const c0 = l(l(get(i, j, k), get(i + 1, j, k), u), l(get(i, j + 1, k), get(i + 1, j + 1, k), u), v);
    const c1 = l(l(get(i, j, k + 1), get(i + 1, j, k + 1), u), l(get(i, j + 1, k + 1), get(i + 1, j + 1, k + 1), u), v);
    return l(c0, c1, w) + Math.sqrt(far);
  };
  return { ...h, at };
}
