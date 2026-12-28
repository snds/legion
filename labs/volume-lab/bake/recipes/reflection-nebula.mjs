// Cold dust lit by nearby stars that are not hot enough to make gas glow, in the family of the
// Pleiades and the Iris nebula. No emission at all: every bit of light here is starlight off dust.
import { fbm, noise3, ridged, smoothstep, clamp } from '../noise.mjs';
import { LINES, LINE_PALETTES } from './palettes.mjs';

export default {
  name: 'Reflection nebula', kind: 'Dust lit by nearby stars',
  note: 'Generated. In the family of the Pleiades and the Iris Nebula.',
  half: [1, 0.76, 0.76], sizePc: 3, emitters: LINES, palettes: LINE_PALETTES,
  look: { palette: 'natural', exposure: 1, density: 1, scatter: 1.4, detail: 0.6, detailScale: 7, view: { yaw: -0.35, pitch: 0.12, dist: 2.7, fov: 32 } },
  edgeFade: 0.7, bounce: 0.35, lightCore: 0.07,
  lights: [
    { pos: [-0.1, 0.06, 0.08], power: 0.11, color: [0.42, 0.66, 1], size: 2.6 },
    { pos: [0.42, -0.14, -0.1], power: 0.03, color: [0.6, 0.78, 1], size: 1.7 },
    { pos: [-0.55, -0.2, 0.2], power: 0.009, color: [1, 0.72, 0.42], size: 1.3 },
  ],
  sample(x, y, z, out) {
    // Threads combed in one direction, as magnetic fields do to real cirrus.
    const wx = x + 0.13 * fbm(x * 2, y * 2, z * 2, 3, 3), wy = y + 0.13 * fbm(x * 2, y * 2, z * 2, 3, 7);
    const u = wx * 0.8 + wy * 0.6, v = -wx * 0.6 + wy * 0.8;
    const body = clamp(0.3 + 1.5 * fbm(x * 1.5, y * 1.7, z * 1.7, 5, 13));
    const threads = ridged(u * 2.2, v * 9, z * 9, 4, 29);
    const lane = smoothstep(0.05, 0.4, fbm(x * 1.3 + 4, y * 1.6, z * 1.4, 4, 43) - 0.35 * y);
    // Starlight pushes dust back, leaving a small clear pocket around the main star.
    const pocket = smoothstep(0.03, 0.2, Math.hypot(x + 0.1, y - 0.06, z - 0.08));
    out.dust = pocket * (2.2 * body ** 3 * (0.12 + 2.4 * threads ** 3) + 7 * lane * body * (0.6 + 0.6 * noise3(x * 6, y * 6, z * 6, 5)));
  },
};
