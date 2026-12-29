import { expect, test } from 'vitest';
import { buildHaze, buildSkip, type Vec3 } from '../src/runtime/gas-volume';

test('skipping empty space never jumps over gas', () => {
  const grid: Vec3 = [32, 28, 24], main = new Uint8Array(32 * 28 * 24 * 4);
  const full = [[3, 5, 7], [30, 20, 22], [16, 14, 1]];
  for (const [i, j, k] of full) main[((k * 28 + j) * 32 + i) * 4 + 3] = 9;
  const { data, dims } = buildSkip(main, grid);
  for (let k = 0; k < dims[2]; k++) for (let j = 0; j < dims[1]; j++) for (let i = 0; i < dims[0]; i++) {
    // Nearest full block, measured the slow way.
    const near = Math.min(...full.map(([a, b, c]) => Math.max(Math.abs((a >> 2) - i), Math.abs((b >> 2) - j), Math.abs((c >> 2) - k))));
    const got = data[(k * dims[1] + j) * dims[0] + i];
    expect(got).toBeLessThanOrEqual(near);
    expect(got).toBeGreaterThanOrEqual(near - 1); // still skips nearly as far as it could
  }
});

test('haze is only claimed where nothing nearby is dense or uneven', () => {
  const grid: Vec3 = [32, 32, 32], main = new Uint8Array(32 ** 3 * 4).fill(60);
  main[((16 * 32 + 16) * 32 + 16) * 4 + 3] = 255; // one dense cell in even haze
  const h = buildHaze(main, grid, 90), at = (i: number, j: number, k: number) => h[(k * 8 + j) * 8 + i];
  expect(at(0, 0, 0)).toBe(255);
  for (const d of [-1, 0, 1]) expect(at(4 + d, 4, 4 - d)).toBe(0);
  expect(buildHaze(main, grid, 50).some((v) => v > 0)).toBe(false); // too thick everywhere
});
