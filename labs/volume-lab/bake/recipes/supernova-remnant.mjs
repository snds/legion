// The blast wave of an exploded star, in the family of the Veil and Cassiopeia A.
// Nothing here is lit by a star. The gas glows because the shock hit it, so the recipe writes
// the glow itself: oxygen just behind the shock, hydrogen and sulfur where gas has cooled.
import { fbm, noise3, clamp, smoothstep } from '../noise.mjs';
import { LINES, LINE_PALETTES } from './palettes.mjs';

const sheet = (n, w) => Math.exp(-((n / w) ** 2)); // bright where the noise crosses zero: thin sheets

export default {
  name: 'Supernova remnant', kind: 'Blast wave of an exploded star',
  note: 'Generated. In the family of the Veil Nebula and Cassiopeia A.',
  half: [1, 1, 1], sizePc: 26, emitters: LINES, palettes: LINE_PALETTES,
  look: { palette: 'natural', exposure: 3.2, density: 1, detail: 0.35, detailScale: 10, view: { yaw: 0.4, pitch: 0.25, dist: 3.3, fov: 32 } },
  lights: [],
  sample(x, y, z, out) {
    const R = Math.hypot(x, y, z) + 1e-5, ux = x / R, uy = y / R, uz = z / R;
    // The wave ran faster into thin gas, so the ball is lopsided and dented.
    const front = 0.74 + 0.13 * fbm(ux * 1.6, uy * 1.6, uz * 1.6, 4, 31);
    const q = R / front;
    if (q > 1.12) return;
    const wx = x + 0.07 * noise3(x * 3, y * 3, z * 3, 1), wy = y + 0.07 * noise3(x * 3, y * 3, z * 3, 2), wz = z + 0.07 * noise3(x * 3, y * 3, z * 3, 3);
    const patch = smoothstep(-0.18, 0.42, fbm(ux * 2.2, uy * 2.2, uz * 2.2, 3, 41)); // where the surroundings were dense
    const band = Math.exp(-(((q - 0.93) / 0.07) ** 2)), inside = smoothstep(1, 0.8, q) * smoothstep(0.25, 0.8, q);
    // Stretched along the surface: sheets seen edge-on read as long threads.
    const f1 = sheet(fbm(wx * 3, wy * 3, wz * 3, 4, 53), 0.028), f2 = sheet(fbm(wx * 4.6, wy * 4.6, wz * 4.6, 4, 67), 0.024);
    const rim = Math.exp(-(((q - 1) / 0.012) ** 2));
    const a = (band * 1.5 + inside * 0.3) * (0.08 + patch);
    out.glow[0] = a * f1 * 1.5 + rim * 0.22 * (0.3 + patch);
    out.glow[1] = a * f2 * 1.9 + a * f1 * 0.5 + rim * 0.1 + 0.012 * inside;
    out.glow[2] = a * f1 * clamp(0.4 + 1.6 * noise3(x * 3.7, y * 3.7, z * 3.7, 71)) * 1.6;
    out.dust = 0.5 * a * f1 + 0.12 * inside * patch;
  },
};
