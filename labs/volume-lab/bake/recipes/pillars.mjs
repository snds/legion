// Star-forming pillars, after the Pillars of Creation (Eagle Nebula).
// Shape: NASA/STScI's model, so silhouette and depth order are theirs. Gas, dust and small-scale
// roughness are procedural. The rims are not painted: they are where starlight stops (see passes.mjs).
import { loadShape } from '../shape.mjs';
import { fbm, noise3, ridged, smoothstep, clamp } from '../noise.mjs';
import { LINES, LINE_PALETTES } from './palettes.mjs';

const shape = loadShape('pillars'), [lo, hi] = shape.bounds;
// Mesh units -> baker units. Room is left around the pillars for the glowing gas.
const S = 1 / 54, C = [(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2 + 2, (lo[2] + hi[2]) / 2];
const FOOT = -5; // below this height the model's rounded feet are replaced by straight columns
const half = [0.92, 0.94, 1.0];

export default {
  size: 192, name: 'Pillars of Creation', kind: 'Star-forming pillars',
  note: 'Shape and depth order from the NASA/STScI model. Gas, dust, and fine detail are generated.',
  credit: shape.credit,
  half, sizePc: 2.2, // the tall pillar, 70 mesh units, is about 1.4 parsecs (4 to 5 light-years)
  emitters: LINES, palettes: LINE_PALETTES,
  look: { palette: 'hubble', exposure: 1.9, density: 1, detail: 0.42, detailScale: 9, view: { yaw: 0, pitch: 0.02, dist: 2.75, fov: 32 } },
  lines: { oiii: 1.6, oiiiAt: 1.1, sii: 1.1, front: 0.6 },
  edgeFade: 0.72, edgeRound: 0.86, uvDust: 0.5, bounce: 0.6, lightCore: 0.25,
  // The cluster NGC 6611 sits above the pillars. Two stars stand in for it, so rims wrap a little.
  // ESO's MUSE study puts the left pillar behind the cluster and the others in front of it, so the
  // stars sit between them: the left pillar shows its lit face, the others their shaded side.
  lights: [
    { pos: [0.5, 1.6, -0.34], uv: 1.1, hard: 1.2, power: 0.5, color: [0.72, 0.85, 1.0], size: 2.2 },
    { pos: [-0.55, 1.5, -0.2], uv: 0.5, hard: 1.0, power: 0.22, color: [0.78, 0.88, 1.0], size: 1.8 },
  ],
  sample(x, y, z, out) {
    const mx = x / S + C[0], my = Math.max(y / S + C[1], FOOT), mz = z / S + C[2];
    // Rough the surface up, more along the direction the starlight strips it (down and away).
    const warp = 2.6 * fbm(x * 5, y * 3.2, z * 5, 3, 11);
    let d = shape.at(mx + warp, my + 0.6 * warp, mz - warp);
    d += 1.7 * fbm(x * 11, y * 6, z * 11, 4, 23) + 1.1 * (0.45 - ridged(x * 17, y * 8, z * 17, 3, 37));
    // Spread the feet and rough them up, so they grow out of the cloud instead of standing on it.
    const foot = smoothstep(-0.2, -0.72, y);
    d -= foot * (3 + 7 * fbm(x * 6, y * 4, z * 6, 4, 61));
    // The model's pillars have closed, rounded feet. Bury them in a cloud bank instead.
    const bank = (y + 0.66 + 0.42 * Math.max(0, Math.hypot(x, z * 0.7) - 0.4) + 0.22 * fbm(x * 2.4, 3, z * 2.4, 4, 51) + 0.07 * fbm(x * 9, y * 9, z * 9, 3, 57)) * 54;
    const k = 13, h = clamp(0.5 + 0.5 * (bank - d) / k);
    d = bank * (1 - h) + d * h - k * h * (1 - h);
    const core = smoothstep(0.6, -1.4, d);
    const clump = 0.55 + 0.9 * ridged(x * 7, y * 5, z * 7, 3, 71);
    out.dust = 46 * core * clump;
    // Gas streaming off the lit surface, thinning with distance, plus a faint glow filling the cavity.
    const flow = Math.exp(-Math.max(d, 0) / 1.5) * (0.6 + 0.8 * ridged(x * 13, y * 5, z * 13, 3, 83));
    const veil = clamp(0.5 + 0.9 * fbm(x * 1.8, y * 1.5, z * 1.8, 4, 97));
    out.gas = 3.2 * core * clump + 0.34 * flow + 0.17 * veil + 0.03 * noise3(x * 6, y * 6, z * 6, 5);
    out.dust += 0.1 * veil * veil;
  },
};
