// The Unreal importer is a second reader of .gvol. These small files, and the numbers in expected.json,
// are what both must agree on. After a deliberate format change: WRITE_FIXTURES=1 npm run volumes:test
import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { deflateSync, inflateSync } from 'node:zlib';
import { expect, test } from 'vitest';
import { bake } from '../bake/bake.mjs';
import { encodeByte, pack, unpack } from '../src/format.mjs';
import { buildHaze, buildSkip, readGas } from '../src/runtime/gas-volume';

const dir = new URL('../../../engine/unreal/PlanetCompilerHost/Plugins/LegionVolumes/Tests/', import.meta.url);
const file = (n: string) => new URL(n, dir);
/** FNV-1a, because it is three lines in either language. */
const hash = (d: Uint8Array) => { let h = 2166136261; for (const b of d) h = Math.imul(h ^ b, 16777619) >>> 0; return h; };

async function build() {
  const gas = await bake('planetary-nebula', { size: 32 });
  // A kind nobody draws yet: signed distance, mirrored tiles, no starlight, fields no reader knows.
  const size: [number, number, number] = [6, 5, 4], n = 120, data = Uint8Array.from({ length: n * 2 }, (_, i) => (i * 37) & 255);
  const cloud = pack({ id: 'unknown-kind', name: 'Unknown kind', half: [1, 0.5, 1], renderer: 'no-such-renderer', settings: { anything: 1 }, fromTheFuture: true }, [
    { name: 'shape', size, wrap: 'mirror', data, channels: [{ name: 'edge distance', role: 'edge-distance', code: 'linear', min: -500, max: 500 }, { name: 'density', role: 'density', code: 'linear', max: 1 }] },
  ], (b) => deflateSync(b, { level: 9 }));
  return { 'gas-small.gvol': gas.bytes as Uint8Array, 'unknown-kind.gvol': cloud };
}

async function describeFiles(names: string[]) {
  const out: Record<string, unknown> = {};
  for (const name of names) {
    const { header, grids } = await unpack(new Uint8Array(readFileSync(file(name))), (b) => new Uint8Array(inflateSync(b)));
    const e: Record<string, unknown> = { renderer: header.renderer, grids: grids.map((g) => ({ name: g.name, size: g.size, wrap: g.wrap ?? 'clamp', roles: g.channels.map((c) => c.role), hash: hash(g.data) })) };
    if (header.renderer === 'baked-gas') {
      const { info, main } = readGas(header, grids), skip = buildSkip(main, info.grid), thinDust = encodeByte(0.02 / (2 / Math.max(...info.grid)), info.dustMax);
      e.thinDust = thinDust; e.skipHash = hash(skip.data); e.hazeHash = hash(buildHaze(main, info.grid, thinDust));
    }
    out[name] = e;
  }
  return out;
}

test('shared test files still read the same', async () => {
  const names = ['gas-small.gvol', 'unknown-kind.gvol'];
  if (process.env.WRITE_FIXTURES) {
    for (const [n, b] of Object.entries(await build())) writeFileSync(file(n), b);
    writeFileSync(file('expected.json'), JSON.stringify(await describeFiles(names), null, 1) + '\n');
  }
  expect(names.every((n) => existsSync(file(n)))).toBe(true);
  expect(await describeFiles(names)).toEqual(JSON.parse(readFileSync(file('expected.json'), 'utf8')));
});
