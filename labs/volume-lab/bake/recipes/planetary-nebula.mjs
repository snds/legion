// A dying star's shed shell, in the family of the Ring and Helix nebulae.
// One hot star in the middle. The oxygen core and the red outer edge both come from its
// ultraviolet light running out on the way through the shell.
import { fbm, noise3, ridged, smoothstep, rng } from '../noise.mjs';
import { LINES, LINE_PALETTES } from './palettes.mjs';

const knots = (() => { // small dense blobs with tails pointing away from the star, like the Helix's "comets"
  const r = rng(77), a = [];
  for (let i = 0; i < 150; i++) {
    const t = r() * Math.PI * 2, u = (r() - 0.5) * 0.9, q = 0.34 + r() * 0.16, c = Math.sqrt(1 - u * u);
    a.push([Math.cos(t) * c, u, Math.sin(t) * c, q, 0.009 + r() * 0.006]);
  }
  return a;
})();

export default {
  name: 'Planetary nebula', kind: 'Shell shed by a dying star',
  note: 'Generated. In the family of the Ring and Helix nebulae.',
  half: [1, 1, 1], sizePc: 1, emitters: LINES, palettes: LINE_PALETTES,
  look: { palette: 'natural', exposure: 0.75, density: 1, detail: 0.45, detailScale: 8, view: { yaw: 0.5, pitch: 1.0, dist: 2.9, fov: 32 } },
  lines: { oiii: 5, oiiiAt: 3.2, sii: 0.7, front: 0.35 },
  uvDust: 1, lightCore: 0.08,
  lights: [{ pos: [0, 0, 0], uv: 0.06, hard: 2.4, power: 0.12, color: [0.7, 0.84, 1], size: 1.4 }],
  sample(x, y, z, out) {
    const w = 0.05 * fbm(x * 4, y * 4, z * 4, 4, 5);
    // A barrel: thick around the waist, open and faint at the poles (long axis = y).
    const rr = Math.hypot(x, z) + w, r = Math.hypot(x, y * 0.72, z) + w, polar = Math.abs(y) / (Math.hypot(x, y, z) + 1e-4);
    const waist = 0.25 + 0.95 * (1 - smoothstep(0.25, 0.95, polar));
    const shell = Math.exp(-(((r - 0.45) / 0.085) ** 2)) * waist;
    const fil = 0.35 + 1.1 * ridged(x * 6, y * 6, z * 6, 4, 9);
    const inner = 0.2 * smoothstep(0.5, 0.2, r);
    const halo = 0.2 * smoothstep(0.92, 0.5, r) * smoothstep(0.42, 0.56, r) * (0.3 + 1.2 * ridged(x * 3.2, y * 3.2, z * 3.2, 4, 19));
    let k = 0;
    for (const [a, b, c, at, s] of knots) {
      const out2 = x * a + y * b + z * c, along = out2 - at, side = Math.max(0, x * x + y * y + z * z - out2 * out2);
      const q = side / (s * s) + (along < 0 ? (along / s) ** 2 : (along / (s * 7)) ** 2);
      if (q < 9) k += Math.exp(-q) * (along < 0 ? 1 : 1 / (1 + along * 12));
    }
    out.gas = 1.5 * shell * fil + inner * (0.8 + 0.4 * noise3(x * 5, y * 5, z * 5, 3)) + halo + 0.9 * k;
    out.dust = 1.1 * shell * fil * fil * smoothstep(0.4, 0.52, rr) + 45 * k;
  },
};
