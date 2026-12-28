// .gvol — one file format for every baked gas object. Shared by the baker and the viewer.
//
//   bytes 0-3   "GVOL"
//   bytes 4-7   header length, uint32 little-endian
//   header      JSON (UTF-8): object facts, grid sizes, code ranges, palettes, lights
//   payload     deflate of: main grid (4 planes), then light grid (3 planes)
//
// MAIN grid, RGBA. R, G, B are three EMITTERS, not screen colors. The header's palettes say
// what color each emitter is, so one bake can be shown in natural or Hubble-style color.
// A is extinction: how much light dust removes per unit length.
// LIGHT grid, RGB, coarser. Starlight arriving at each point, already dimmed by dust on the way.
//
// Every value is stored as one byte on a log curve, because gas spans a brightness range
// far wider than 255 even steps can hold.

export const LOG_K = 255; // curve strength: value = max * (e^(b * ln(1+K)) - 1) / K

export function encodeByte(v, max) {
  if (!(v > 0) || max <= 0) return 0;
  const b = Math.log1p((Math.min(v, max) / max) * LOG_K) / Math.log1p(LOG_K);
  return Math.round(b * 255);
}
export function decodeByte(b, max) {
  return (max * Math.expm1((b / 255) * Math.log1p(LOG_K))) / LOG_K;
}

/** Interleaved bytes -> planes of row-to-row differences. Same data, but it compresses far better. */
export function toPlanes(data, channels, nx) {
  const n = data.length / channels, out = new Uint8Array(data.length);
  for (let c = 0; c < channels; c++) {
    let o = c * n, prev = 0;
    for (let i = 0; i < n; i++) {
      if (i % nx === 0) prev = 0;
      const v = data[i * channels + c];
      out[o++] = (v - prev) & 255; prev = v;
    }
  }
  return out;
}
export function fromPlanes(planes, channels, nx) {
  const n = planes.length / channels, out = new Uint8Array(planes.length);
  for (let c = 0; c < channels; c++) {
    let o = c * n, prev = 0;
    for (let i = 0; i < n; i++) {
      if (i % nx === 0) prev = 0;
      prev = (prev + planes[o++]) & 255;
      out[i * channels + c] = prev;
    }
  }
  return out;
}

export function pack(header, main, light, deflate) {
  const a = toPlanes(main, 4, header.grid[0]), b = toPlanes(light, 3, header.lightGrid[0]);
  const raw = new Uint8Array(a.length + b.length);
  raw.set(a); raw.set(b, a.length);
  const body = deflate(raw);
  const h = new TextEncoder().encode(JSON.stringify(header));
  const out = new Uint8Array(8 + h.length + body.length);
  out.set([71, 86, 79, 76]);
  new DataView(out.buffer).setUint32(4, h.length, true);
  out.set(h, 8); out.set(body, 8 + h.length);
  return out;
}

/** `inflate` may be sync (Node zlib) or async (browser DecompressionStream). */
export async function unpack(bytes, inflate) {
  if (bytes[0] !== 71 || bytes[1] !== 86 || bytes[2] !== 79 || bytes[3] !== 76) throw new Error('Not a .gvol file');
  const n = new DataView(bytes.buffer, bytes.byteOffset).getUint32(4, true);
  const header = JSON.parse(new TextDecoder().decode(bytes.subarray(8, 8 + n)));
  if (header.version !== 1) throw new Error(`.gvol version ${header.version} is not supported`);
  const raw = await inflate(bytes.subarray(8 + n));
  const [x, y, z] = header.grid, [lx, ly, lz] = header.lightGrid;
  const nm = x * y * z * 4, nl = lx * ly * lz * 3;
  if (raw.length !== nm + nl) throw new Error(`.gvol payload is ${raw.length} bytes, expected ${nm + nl}`);
  return { header, main: fromPlanes(raw.subarray(0, nm), 4, x), light: fromPlanes(raw.subarray(nm), 3, lx) };
}
