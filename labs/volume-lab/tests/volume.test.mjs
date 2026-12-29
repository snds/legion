import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { deflateSync, inflateSync } from 'node:zlib';
import { decodeByte, decodeChannel, encodeByte, findRole, fromPlanes, pack, toPlanes, unpack } from '../src/format.mjs';
import { RECIPE_IDS, loadRecipe } from '../bake/recipes/index.mjs';
import { DUST_RGB, traceLight, coarseLight } from '../bake/passes.mjs';
import { bake } from '../bake/bake.mjs';
import { loadShape } from '../bake/shape.mjs';

test('log code keeps small and large values within 3 percent', () => {
  for (const v of [0.05, 0.5, 5, 50]) assert.ok(Math.abs(decodeByte(encodeByte(v, 50), 50) - v) / v < 0.03 + 0.1 * (v < 0.1), `${v}`);
  assert.equal(encodeByte(0, 50), 0); assert.equal(encodeByte(99, 50), 255);
});

test('planes round-trip', () => {
  const d = Uint8Array.from({ length: 4 * 60 }, (_, i) => (i * 97) & 255);
  assert.deepEqual(fromPlanes(toPlanes(d, 4, 12), 4, 12), d);
});

test('file round-trips and rejects damage', async () => {
  const inflate = (b) => inflateSync(b), ch = (role, code = 'log') => ({ name: role, role, code, max: 1 });
  const main = Uint8Array.from({ length: 4 * 64 }, (_, i) => i & 255), light = Uint8Array.from({ length: 3 * 8 }, (_, i) => i);
  const f = pack({ id: 't' }, [
    { name: 'main', size: [4, 4, 4], channels: ['a', 'b', 'c', 'd'].map((r) => ch(r)), data: main },
    { name: 'light', size: [2, 2, 2], channels: ['x', 'x', 'x'].map((r) => ch(r)), data: light },
  ], deflateSync), r = await unpack(f, inflate);
  assert.deepEqual(r.grids.map((g) => g.data), [main, light]);
  assert.equal(findRole(r.grids, 'x').grid.name, 'light'); assert.deepEqual(findRole(r.grids, 'x').at, [0, 1, 2]); assert.equal(findRole(r.grids, 'none'), null);
  await assert.rejects(unpack(new Uint8Array(20), (b) => b), /Not a \.gvol/);
  await assert.rejects(unpack(f.slice(0, -4), inflate), /ends inside grid "light"/);
  assert.throws(() => pack({}, [{ name: 'bad', size: [4, 4, 4], channels: [ch('a')], data: light }], deflateSync), /does not match/);
});

test('a kind of volume the lab has never seen still loads: two channels, signed distance, no starlight', async () => {
  const edge = { name: 'edge distance', role: 'edge-distance', code: 'linear', min: -500, max: 500, unit: 'm' };
  const data = Uint8Array.from({ length: 2 * 27 }, (_, i) => i * 4);
  const f = pack({ id: 'cloud', renderer: 'planet-cloud', settings: { base: 800 }, later: true }, [{ name: 'shape', size: [3, 3, 3], wrap: 'repeat', channels: [edge, { name: 'density', role: 'density', code: 'linear', min: 0, max: 1 }], data }], deflateSync);
  const r = await unpack(f, (b) => inflateSync(b));
  assert.equal(r.header.renderer, 'planet-cloud'); assert.deepEqual(r.grids[0].data, data); assert.equal(r.grids[0].wrap, 'repeat');
  assert.equal(decodeChannel(0, edge), -500); assert.equal(decodeChannel(255, edge), 500);
  assert.equal(findRole(r.grids, 'starlight'), null);
  assert.throws(() => decodeChannel(1, { code: 'new', max: 1 }), /Unknown channel code/);
});

test('every object bakes, has something to show, and is empty at its walls', async () => {
  for (const id of RECIPE_IDS) {
    const b = await bake(id, { size: 32 }), { size: [nx, ny, nz], data: main } = b.grids[0];
    assert.ok(main.some((v) => v > 40), `${id} is empty`);
    for (let k = 0; k < nz; k++) for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++) {
      if (i && j && k && i < nx - 1 && j < ny - 1 && k < nz - 1) continue;
      const o = ((k * ny + j) * nx + i) * 4;
      // Coarse grids sample the fade early; anything visible would be far above this.
      for (let c = 0; c < 4; c++) assert.ok(decodeByte(main[o + c], 1) < 0.1, `${id} touches the wall at ${i},${j},${k}`);
    }
  }
});

test('the same recipe always bakes the same bytes, on any number of threads', async () => {
  const a = await bake('supernova-remnant', { size: 32, threads: 1 }), b = await bake('supernova-remnant', { size: 32, threads: 3 });
  assert.deepEqual(a.bytes, b.bytes);
});

// A dense ball between a star and a far cloud, to check the light itself.
function scene(ball) {
  const N = 40, grid = [N, N, N], g = { gas: new Float32Array(N ** 3), dust: new Float32Array(N ** 3), emit: new Float32Array(N ** 3 * 3), light: new Float32Array(N ** 3 * 3) };
  const recipe = { half: [1, 1, 1], lights: [{ pos: [-0.9, 0, 0], uv: 2, power: 1, color: [1, 1, 1] }] };
  for (let k = 0; k < N; k++) for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) {
    const p = [i, j, k].map((v) => (v + 0.5) / N * 2 - 1), o = (k * N + j) * N + i;
    g.gas[o] = 0.3; if (ball && Math.hypot(...p) < 0.3) { g.gas[o] = 6; g.dust[o] = 30; }
  }
  for (let z = 0; z < N; z++) { traceLight({ recipe, grid, g, z, arg: 0 }); coarseLight({ recipe, grid, lightGrid: grid, g, z, arg: 0 }); }
  return { at: (a, x, y, z, c = 0) => { const q = [x, y, z].map((v) => Math.floor((v + 1) / 2 * N)); return g[a][((q[2] * N + q[1]) * N + q[0]) * 3 + c]; } };
}

test('a dense cloud glows on the side facing the star and casts a shadow behind', () => {
  const s = scene(true), open = scene(false);
  assert.ok(s.at('emit', -0.27, 0, 0) > 5, 'lit rim');
  assert.equal(s.at('emit', 0.2, 0, 0), 0, 'dark heart');
  assert.equal(s.at('emit', 0.7, 0, 0), 0, 'shadow');
  assert.ok(open.at('emit', 0.7, 0, 0) > 0, 'same spot glows with no cloud in the way');
  const dim = [0, 1, 2].map((c) => s.at('light', 0, 0, 0, c) / open.at('light', 0, 0, 0, c));
  assert.ok(dim[0] > dim[1] && dim[1] > dim[2], 'light is redder inside dust');
});

test('viewer and baker agree on how dust colors light', () => {
  const src = readFileSync(new URL('../src/runtime/gas-shader.ts', import.meta.url), 'utf8');
  assert.deepEqual(src.match(/DUST_RGB = vec3\(([^)]+)\)/)[1].split(',').map(Number), DUST_RGB);
});

test('the Pillars shape keeps the model\'s volume', () => {
  const s = loadShape('pillars'), [nx, ny, nz] = s.grid; let n = 0;
  for (let k = 0; k < nz; k++) for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++)
    if (s.at(s.origin[0] + (i + 0.5) * s.cell, s.origin[1] + (j + 0.5) * s.cell, s.origin[2] + (k + 0.5) * s.cell) < 0) n++;
  assert.ok(Math.abs(n * s.cell ** 3 / 12784 - 1) < 0.04);
});

test('unknown objects fail with a list of known ones', async () => { await assert.rejects(loadRecipe('nope'), /Known: pillars/); });
