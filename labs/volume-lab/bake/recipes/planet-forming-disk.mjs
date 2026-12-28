// A young star still being built, in the family of HH 30 and HL Tauri. Not a nebula: included to
// show the method covers other gas and dust. The disk is lit dust with a dark waist, and the two
// jets glow on their own.
import { fbm, noise3, ridged, smoothstep } from '../noise.mjs';
import { LINES, LINE_PALETTES } from './palettes.mjs';

const GAPS = [[0.25, 0.028], [0.42, 0.035], [0.6, 0.042]]; // radius and width swept clear by planets

export default {
  size: 192, name: 'Planet-forming disk', kind: 'Young star with disk and jets',
  note: 'Generated. In the family of HH 30 and HL Tauri. Not to scale vertically.',
  half: [0.9, 1, 0.9], sizePc: 0.003, emitters: LINES, palettes: LINE_PALETTES,
  look: { palette: 'natural', exposure: 0.5, density: 1, scatter: 3.4, detail: 0.3, detailScale: 9, view: { yaw: 0.3, pitch: 0.55, dist: 2.7, fov: 32 } },
  bounce: 0.3, lightCore: 0.34,
  lights: [{ pos: [0, 0, 0], power: 0.05, color: [1, 0.78, 0.52], size: 1.8 }],
  sample(x, y, z, out) {
    const r = Math.hypot(x, z), ay = Math.abs(y);
    const h = 0.008 + 0.07 * Math.pow(r, 1.25); // disk gets thicker outward, so its faces catch light
    let ring = smoothstep(0.05, 0.1, r) * smoothstep(0.84, 0.62, r);
    for (const [q, w] of GAPS) ring *= 1 - 0.985 * Math.exp(-(((r - q) / w) ** 2));
    // Swirl noise with the orbit so streaks follow it.
    const a = Math.atan2(z, x) + 1.1 / Math.sqrt(r + 0.06), cx = Math.cos(a) * r, cz = Math.sin(a) * r;
    const tex = Math.max(0.1, 0.8 + 1.5 * fbm(cx * 7, y * 14, cz * 7, 5, 17));
    out.dust = 60 * ring * tex * Math.exp(-0.5 * (y / h) ** 2) / (0.35 + 2.2 * r);
    // Thin leftover envelope with a cavity cleared along the jets.
    const cavity = smoothstep(0.75, 1.5, r / (0.1 + 0.42 * Math.pow(ay, 0.7)));
    out.dust += 0.35 * cavity * smoothstep(0.95, 0.3, Math.hypot(r, y)) * (0.35 + 0.9 * ridged(x * 3, y * 3, z * 3, 4, 23));
    // Jets: knots thrown out in pulses, wobbling slightly.
    const wob = 0.02 * Math.sin(ay * 9 + (y > 0 ? 0 : 1.3)) * ay, jr = Math.hypot(x - wob, z + wob * 0.6), w = 0.012 + 0.035 * ay;
    const pulse = 0.12 + Math.pow(0.5 + 0.5 * Math.sin(ay * 31 - 2 * ay * ay + (y > 0 ? 0 : 0.9)), 4);
    const jet = Math.exp(-((jr / w) ** 2)) * pulse * smoothstep(0.02, 0.07, ay) * smoothstep(0.97, 0.45, ay) * (0.8 + 0.5 * noise3(x * 30, y * 14, z * 30, 6));
    out.glow[0] = 9 * jet; out.glow[2] = 9 * jet * smoothstep(0.1, 0.6, ay); out.glow[1] = 6 * jet * smoothstep(0.35, 0.05, ay);
  },
};
