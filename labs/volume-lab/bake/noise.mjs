// Deterministic noise for the baker. Same seed, same machine-independent result:
// everything is integer hashing plus basic float maths (no Math.random, no Math.sin hashes).

function hash(x, y, z, s) {
  let h = Math.imul(x, 0x27d4eb2d) ^ Math.imul(y, 0x165667b1) ^ Math.imul(z, 0x9e3779b1) ^ s;
  h = Math.imul(h ^ (h >>> 15), 0x85ebca6b);
  h = Math.imul(h ^ (h >>> 13), 0xc2b2ae35);
  return h ^ (h >>> 16);
}

// Dot product with one of the 12 cube-edge gradients (Perlin 2002).
function grad(h, x, y, z) {
  switch (h & 15) {
    case 0: case 12: return x + y;
    case 1: case 13: return -x + y;
    case 2: return x - y;
    case 3: return -x - y;
    case 4: return x + z;
    case 5: return -x + z;
    case 6: return x - z;
    case 7: return -x - z;
    case 8: return y + z;
    case 9: case 14: return -y + z;
    case 10: return y - z;
    default: return -y - z;
  }
}

/** Gradient noise, roughly -1..1. */
export function noise3(x, y, z, seed = 0) {
  const xi = Math.floor(x), yi = Math.floor(y), zi = Math.floor(z);
  const fx = x - xi, fy = y - yi, fz = z - zi;
  const u = fx * fx * fx * (fx * (fx * 6 - 15) + 10);
  const v = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
  const w = fz * fz * fz * (fz * (fz * 6 - 15) + 10);
  const a00 = grad(hash(xi, yi, zi, seed), fx, fy, fz);
  const a10 = grad(hash(xi + 1, yi, zi, seed), fx - 1, fy, fz);
  const a01 = grad(hash(xi, yi + 1, zi, seed), fx, fy - 1, fz);
  const a11 = grad(hash(xi + 1, yi + 1, zi, seed), fx - 1, fy - 1, fz);
  const b00 = grad(hash(xi, yi, zi + 1, seed), fx, fy, fz - 1);
  const b10 = grad(hash(xi + 1, yi, zi + 1, seed), fx - 1, fy, fz - 1);
  const b01 = grad(hash(xi, yi + 1, zi + 1, seed), fx, fy - 1, fz - 1);
  const b11 = grad(hash(xi + 1, yi + 1, zi + 1, seed), fx - 1, fy - 1, fz - 1);
  const a0 = a00 + (a10 - a00) * u, a1 = a01 + (a11 - a01) * u;
  const b0 = b00 + (b10 - b00) * u, b1 = b01 + (b11 - b01) * u;
  const a = a0 + (a1 - a0) * v, b = b0 + (b1 - b0) * v;
  return a + (b - a) * w;
}

/** Cloudy noise: octaves summed, roughly -1..1. */
export function fbm(x, y, z, octaves, seed = 0, gain = 0.5) {
  let sum = 0, amp = 1, norm = 0;
  for (let i = 0; i < octaves; i++) {
    sum += amp * noise3(x, y, z, seed + i * 1013);
    norm += amp; amp *= gain;
    // Lacunarity just off 2 so octaves never line up on the lattice.
    x = x * 2.03 + 17.1; y = y * 2.03 - 9.7; z = z * 2.03 + 4.3;
  }
  return sum / norm;
}

/** Filament noise, 0..1, peaking on thin sheets where the noise crosses zero. */
export function ridged(x, y, z, octaves, seed = 0, gain = 0.5) {
  let sum = 0, amp = 1, norm = 0;
  for (let i = 0; i < octaves; i++) {
    const r = 1 - Math.min(1, Math.abs(noise3(x, y, z, seed + i * 1013)) * 1.7);
    sum += amp * r * r;
    norm += amp; amp *= gain;
    x = x * 2.03 + 17.1; y = y * 2.03 - 9.7; z = z * 2.03 + 4.3;
  }
  return sum / norm;
}

export const clamp = (x, a = 0, b = 1) => (x < a ? a : x > b ? b : x);
export const smoothstep = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };
export const mix = (a, b, t) => a + (b - a) * t;

/** Small seeded random generator for placing knots and stars. */
export function rng(seed) {
  let s = seed >>> 0;
  return () => {
    s = (s + 0x6d2b79f5) >>> 0;
    let t = Math.imul(s ^ (s >>> 15), 1 | s);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}
