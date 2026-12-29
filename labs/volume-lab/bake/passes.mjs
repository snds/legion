// The three passes every object goes through. Nothing here knows what kind of object it is.
//
//   1 fillFields   ask the recipe for gas, dust and self-glow at every cell
//   2 traceLight   per star: walk from the star to every cell, spending its ultraviolet light on
//                  gas and losing light to dust. Where the ultraviolet runs out is the ionization
//                  front, so glowing rims appear on their own instead of being painted.
//   3 coarseLight  per star: visible starlight reaching a coarser grid, in color, for lit dust
//
// Space: the box is centered on 0. Its longest side runs -1..1. Lengths are in those units.

import { clamp, fbm, smoothstep } from './noise.mjs';

export function cellPos(grid, half, i, j, k, out) {
  out[0] = ((i + 0.5) / grid[0] * 2 - 1) * half[0];
  out[1] = ((j + 0.5) / grid[1] * 2 - 1) * half[1];
  out[2] = ((k + 0.5) / grid[2] * 2 - 1) * half[2];
  return out;
}

export function fillFields({ recipe, grid, g, z }) {
  const [nx, ny, nz] = grid, half = recipe.half, p = [0, 0, 0];
  const s = { gas: 0, dust: 0, glow: [0, 0, 0] };
  for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++) {
    cellPos(grid, half, i, j, z, p);
    s.gas = s.dust = s.glow[0] = s.glow[1] = s.glow[2] = 0;
    recipe.sample(p[0], p[1], p[2], s);
    // Fade out before the walls of the box, so the box itself never shows.
    // Rounded and ragged, because a straight fade would still read as a box.
    const a = p[0] / half[0], b = p[1] / half[1], c0 = p[2] / half[2];
    const wall = Math.max(Math.abs(a), Math.abs(b), Math.abs(c0)), start = recipe.edgeFade ?? 0.8;
    const round = Math.sqrt(a * a + b * b + c0 * c0) * (recipe.edgeRound ?? 0.8);
    const rag = wall > start - 0.35 ? 0.3 * fbm(p[0] * 2.3, p[1] * 2.3, p[2] * 2.3, 3, 9001) : 0;
    const f = (1 - smoothstep(0.93, 0.995, wall)) * (1 - smoothstep(start - 0.2, 0.98, Math.max(wall, round) + rag));
    const o = (z * ny + j) * nx + i;
    g.gas[o] = Math.max(0, s.gas) * f;
    g.dust[o] = Math.max(0, s.dust) * f;
    for (let c = 0; c < 3; c++) g.emit[o * 3 + c] = Math.max(0, s.glow[c]) * f;
  }
}

function sampler(grid, half) {
  const [nx, ny, nz] = grid;
  return (a, x, y, z) => { // trilinear, 0 outside the box
    const fx = (x / half[0] * 0.5 + 0.5) * nx - 0.5, fy = (y / half[1] * 0.5 + 0.5) * ny - 0.5, fz = (z / half[2] * 0.5 + 0.5) * nz - 0.5;
    const i = Math.floor(fx), j = Math.floor(fy), k = Math.floor(fz);
    if (i < 0 || j < 0 || k < 0 || i >= nx - 1 || j >= ny - 1 || k >= nz - 1) return 0;
    const u = fx - i, v = fy - j, w = fz - k, o = (k * ny + j) * nx + i, sy = nx, sz = nx * ny;
    const c0 = (a[o] * (1 - u) + a[o + 1] * u) * (1 - v) + (a[o + sy] * (1 - u) + a[o + sy + 1] * u) * v;
    const c1 = (a[o + sz] * (1 - u) + a[o + sz + 1] * u) * (1 - v) + (a[o + sz + sy] * (1 - u) + a[o + sz + sy + 1] * u) * v;
    return c0 * (1 - w) + c1 * w;
  };
}

// Distance from the star at which a ray toward `d` enters the box (0 when the star is inside).
function entry(s, d, half) {
  let t0 = 0;
  for (let a = 0; a < 3; a++) {
    if (Math.abs(d[a]) < 1e-9) continue;
    const t = Math.min((-half[a] - s[a]) / d[a], (half[a] - s[a]) / d[a]);
    if (t > t0) t0 = t;
  }
  return t0;
}

export function traceLight({ recipe, grid, g, z, arg }) {
  const star = recipe.lights[arg];
  if (!(star.uv > 0)) return;
  const [nx, ny] = grid, half = recipe.half, p = [0, 0, 0], d = [0, 0, 0], s = star.pos;
  const at = sampler(grid, half), cell = 2 * Math.max(...half) / Math.max(...grid);
  const hard = star.hard ?? 1, lines = recipe.lines ?? {};
  const oGain = lines.oiii ?? 1, sGain = lines.sii ?? 1, frontDepth = lines.front ?? 0.35;
  const flow = recipe.uvDust ?? 1;
  for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++) {
    const o = (z * ny + j) * nx + i, n = g.gas[o];
    if (n <= 1e-4) continue;
    cellPos(grid, half, i, j, z, p);
    const dx = p[0] - s[0], dy = p[1] - s[1], dz = p[2] - s[2], r = Math.hypot(dx, dy, dz) || 1e-6;
    d[0] = dx / r; d[1] = dy / r; d[2] = dz / r;
    const t0 = Math.min(entry(s, d, half), r), steps = Math.max(1, Math.ceil((r - t0) / (cell * 1.25))), dt = (r - t0) / steps;
    // Ultraviolet budget. Each clump of gas on the way uses up n*n*r*r of it (recombination balance).
    let used = 0, tau = 0, left = 1;
    for (let q = 0; q < steps; q++) {
      const t = t0 + (q + 0.5) * dt, x = s[0] + d[0] * t, y = s[1] + d[1] * t, w = s[2] + d[2] * t;
      const m = at(g.gas, x, y, w);
      used += m * m * t * t * dt; tau += at(g.dust, x, y, w) * dt;
      left = (1 - used / star.uv) * Math.exp(-tau * flow);
      if (left <= 0) break;
    }
    if (left <= 0) continue;
    const ion = smoothstep(0, 0.12, left), em = n * n * ion;
    // Harder light close to the star or in thin gas doubly ionizes oxygen. The weak light just
    // inside the front favors sulfur.
    const u = hard * left * star.uv / (n * r * r + 1e-5);
    const ox = u / (u + (lines.oiiiAt ?? 1)), su = (1 - smoothstep(0, frontDepth, left)) * 0.8 + 0.2 * (1 - ox);
    g.emit[o * 3] += em;
    g.emit[o * 3 + 1] += em * ox * oGain;
    g.emit[o * 3 + 2] += em * su * sGain;
  }
}

// Dust dims blue most and red least. The viewer uses the same three numbers for stars.
export const DUST_RGB = [0.76, 1.0, 1.32];

export function coarseLight({ recipe, grid, lightGrid, g, z, arg }) {
  const star = recipe.lights[arg];
  if (!(star.power > 0)) return;
  const [nx, ny] = lightGrid, half = recipe.half, p = [0, 0, 0], d = [0, 0, 0], s = star.pos;
  const at = sampler(grid, half), cell = 2 * Math.max(...half) / Math.max(...grid);
  for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++) {
    cellPos(lightGrid, half, i, j, z, p);
    const dx = p[0] - s[0], dy = p[1] - s[1], dz = p[2] - s[2], r = Math.hypot(dx, dy, dz) || 1e-6;
    d[0] = dx / r; d[1] = dy / r; d[2] = dz / r;
    const t0 = Math.min(entry(s, d, half), r), steps = Math.max(1, Math.ceil((r - t0) / (cell * 1.5))), dt = (r - t0) / steps;
    let tau = 0;
    for (let q = 0; q < steps && tau < 24; q++) {
      const t = t0 + (q + 0.5) * dt;
      tau += at(g.dust, s[0] + d[0] * t, s[1] + d[1] * t, s[2] + d[2] * t) * dt;
    }
    const o = ((z * ny + j) * nx + i) * 3, soft = recipe.lightCore ?? 0.05;
    const fall = star.power / (r * r + soft * soft);
    for (let c = 0; c < 3; c++) {
      // Second term: light that bounced its way in. It fades slower than the direct beam.
      const t = tau * DUST_RGB[c];
      g.light[o + c] += fall * star.color[c] * (Math.exp(-t) + (recipe.bounce ?? 0.25) * Math.exp(-t * 0.28));
    }
  }
}

/** Highest value that is not a freak outlier: the 99.99th percentile of non-empty cells, and up to 4x past it. */
export function codeMax(a, stride = 1, offset = 0) {
  let max = 0;
  for (let i = offset; i < a.length; i += stride) if (a[i] > max) max = a[i];
  if (!max) return 0;
  const bins = new Uint32Array(4096); let n = 0;
  const lo = Math.log(max) - 18;
  for (let i = offset; i < a.length; i += stride) if (a[i] > 0) { bins[clamp(Math.floor((Math.log(a[i]) - lo) / 18 * 4096), 0, 4095)]++; n++; }
  let need = Math.max(1, Math.floor(n * 1e-4)), b = 4095;
  while (b > 0 && (need -= bins[b]) > 0) b--;
  return Math.min(max, Math.exp(lo + (b + 1) / 4096 * 18) * 4);
}
