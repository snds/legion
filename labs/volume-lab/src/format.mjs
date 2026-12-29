// .gvol — one file format for every baked volume. Shared by the baker, the viewer and the Unreal importer.
//
//   bytes 0-3   "GVOL"
//   bytes 4-7   header length, uint32 little-endian
//   header      JSON (UTF-8), see below
//   payload     one deflate block per grid, in header order
//
// The header describes itself, so new kinds of volume need no new file format:
//   renderer    who knows how to draw this ("baked-gas" today). A reader without that renderer can still load the grids.
//   settings    belongs to the renderer. Nothing else may depend on what is in it.
//   grids[]     { name, size: [x, y, z], bytes, wrap?: "clamp" | "repeat" | "mirror", channels[] }
//   channels[]  { name, role, code: "log" | "linear", min?, max }   1 to 4 per grid, one byte each
// Readers find data by ROLE, never by position. They ignore grids, roles and header fields they do not know.
// `version` goes up only when an old reader would get something WRONG, not when something is added.
//
// Roles used by "baked-gas":
//   emission    light the gas makes. Three EMITTERS, not screen colors: palettes in settings color them.
//   extinction  how much light dust removes per unit length
//   starlight   optional: light reaching each point, already dimmed by dust on the way (red, green, blue)
//
// "log" puts a byte on a log curve, because gas spans a brightness range far wider than 255 even steps
// can hold. "linear" runs evenly from min to max and suits signed values such as distance to an edge.

export const VERSION = 2;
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

/** What a stored byte means, for either code. */
export function decodeChannel(b, { code, min = 0, max }) {
  if (code === 'log') return decodeByte(b, max);
  if (code === 'linear') return min + (b / 255) * (max - min);
  throw new Error(`Unknown channel code "${code}"`);
}

/** `grids` = [{ name, size, channels, data }], data being interleaved bytes. */
export function pack(header, grids, deflate) {
  const blocks = [], list = grids.map(({ data, ...g }) => {
    const [x, y, z] = g.size, n = g.channels.length;
    if (n < 1 || n > 4 || data.length !== x * y * z * n) throw new Error(`Grid "${g.name}" does not match its size and channels`);
    const block = deflate(toPlanes(data, n, x)); blocks.push(block);
    return { ...g, bytes: block.length };
  });
  const h = new TextEncoder().encode(JSON.stringify({ ...header, version: VERSION, grids: list }));
  const out = new Uint8Array(8 + h.length + blocks.reduce((a, b) => a + b.length, 0));
  out.set([71, 86, 79, 76]);
  new DataView(out.buffer).setUint32(4, h.length, true);
  out.set(h, 8);
  let o = 8 + h.length;
  for (const b of blocks) { out.set(b, o); o += b.length; }
  return out;
}

/** `inflate` may be sync (Node zlib) or async (browser DecompressionStream). */
export async function unpack(bytes, inflate) {
  if (bytes[0] !== 71 || bytes[1] !== 86 || bytes[2] !== 79 || bytes[3] !== 76) throw new Error('Not a .gvol file');
  const n = new DataView(bytes.buffer, bytes.byteOffset).getUint32(4, true);
  const { grids: list, ...header } = JSON.parse(new TextDecoder().decode(bytes.subarray(8, 8 + n)));
  if (header.version !== VERSION) throw new Error(`.gvol version ${header.version} is not supported. Bake it again.`);
  const grids = [];
  let o = 8 + n;
  for (const g of list) {
    if (o + g.bytes > bytes.length) throw new Error(`.gvol file ends inside grid "${g.name}"`);
    const [x, y, z] = g.size, raw = await inflate(bytes.subarray(o, o + g.bytes)), want = x * y * z * g.channels.length;
    if (raw.length !== want) throw new Error(`Grid "${g.name}" is ${raw.length} bytes, expected ${want}`);
    grids.push({ ...g, data: fromPlanes(raw, g.channels.length, x) }); o += g.bytes;
  }
  return { header, grids };
}

/** The first grid holding `role`, with the indexes of its channels, or null. */
export function findRole(grids, role) {
  for (const grid of grids) {
    const at = grid.channels.flatMap((c, i) => (c.role === role ? [i] : []));
    if (at.length) return { grid, at };
  }
  return null;
}
