// GasVolume — load any .gvol and put it in a three.js scene.
//
//   const gas = await GasVolume.load('volumes/pillars.gvol');
//   scene.add(gas);                 // move, turn and scale it like any object
//   gas.update(camera, width, height)      // once per frame, before drawing
//   scene.add(gas.makeStars(list))  // stars this gas can hide
//
// Output is premultiplied: color is light added, alpha is how much of the background is hidden.
import {
  AdditiveBlending, BackSide, BoxGeometry, BufferAttribute, BufferGeometry, CustomBlending, Data3DTexture,
  GLSL3, LinearFilter, Matrix3, Matrix4, Mesh, NearestFilter, OneFactor, OneMinusSrcAlphaFactor,
  PerspectiveCamera, Points, RGBAFormat, RedFormat, RepeatWrapping, ShaderMaterial, UnsignedByteType, Vector3,
} from 'three';
import { encodeByte, findRole, unpack, type FileHeader, type Grid } from '../format.mjs';
import { gasFragment, gasVertex, starFragment, starVertex } from './gas-shader';

export type Vec3 = [number, number, number];
/** What a "baked-gas" file puts in its settings. */
interface GasSettings {
  palettes: Record<string, Vec3[]>;
  look: { palette: string; exposure: number; density: number; scatter?: number; detail: number; detailScale: number;
    view: { yaw: number; pitch: number; dist: number; fov: number; target?: Vec3 } };
  lights: { pos: Vec3; color: Vec3; show: boolean; size: number }[];
}
/** One gas object, read out of the file by role. */
export interface GasInfo extends FileHeader, GasSettings {
  sizePc: number; grid: Vec3; lightGrid: Vec3; emitMax: Vec3; dustMax: number; lightMax: number;
}
export function readGas(header: FileHeader, grids: Grid[]): { info: GasInfo; main: Uint8Array; light: Uint8Array } {
  if (header.renderer !== 'baked-gas') throw new Error(`"${header.id}" needs the renderer "${header.renderer}", which this viewer does not have`);
  const glow = findRole(grids, 'emission'), dust = findRole(grids, 'extinction'), star = findRole(grids, 'starlight');
  // The shader reads all four from one texture in this order.
  if (!glow || !dust || glow.grid !== dust.grid || glow.at.join() !== '0,1,2' || dust.at.join() !== '3') throw new Error(`"${header.id}" must hold three emission channels, then extinction, in one grid`);
  if (star && star.grid.channels.length !== 3) throw new Error(`"${header.id}" must hold starlight as three channels`);
  if ([glow.grid, star?.grid].some((g) => g?.channels.some((c) => c.code !== 'log'))) throw new Error(`"${header.id}" must store gas on the log curve`);
  const ch = glow.grid.channels;
  return {
    info: { ...header, ...(header.settings as GasSettings), sizePc: header.sizePc ?? 1, grid: glow.grid.size, lightGrid: star?.grid.size ?? [1, 1, 1],
      emitMax: [ch[0].max, ch[1].max, ch[2].max], dustMax: ch[3].max, lightMax: star?.grid.channels[0].max ?? 0 },
    main: glow.grid.data, light: star?.grid.data ?? new Uint8Array(3),
  };
}
export interface GasStar { pos: Vec3; color: Vec3; size: number }

const BLOCK = 4; // cells per side of one skip block

function tex3(data: Uint8Array, [x, y, z]: Vec3, format: typeof RGBAFormat | typeof RedFormat, linear = true): Data3DTexture {
  const t = new Data3DTexture(data as Uint8Array<ArrayBuffer>, x, y, z);
  t.format = format; t.type = UnsignedByteType; t.unpackAlignment = 1;
  t.minFilter = t.magFilter = linear ? LinearFilter : NearestFilter;
  t.needsUpdate = true;
  return t;
}

/** For each 4x4x4 block: 1 if everything within reach of it is smooth, thin haze, else 0. Haze needs neither
 *  short steps nor fine detail, and it fills most of the space around an object. */
export function buildHaze(main: Uint8Array, grid: Vec3, thinDust: number): Uint8Array {
  const [nx, ny, nz] = grid, [bx, by, bz] = grid.map((v) => Math.ceil(v / BLOCK));
  const lo = new Uint8Array(bx * by * bz * 4).fill(255), hi = new Uint8Array(bx * by * bz * 4), out = new Uint8Array(bx * by * bz);
  for (let k = 0; k < nz; k++) for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++) {
    const o = ((k * ny + j) * nx + i) * 4, b = (((k >> 2) * by + (j >> 2)) * bx + (i >> 2)) * 4;
    for (let c = 0; c < 4; c++) { const v = main[o + c]; if (v < lo[b + c]) lo[b + c] = v; if (v > hi[b + c]) hi[b + c] = v; }
  }
  for (let k = 0; k < bz; k++) for (let j = 0; j < by; j++) for (let i = 0; i < bx; i++) {
    let ok = 1;
    for (let c = 0; c < 4 && ok; c++) {
      let a = 255, z = 0; // over this block and its neighbors, because a long step can end next door
      for (let w = Math.max(0, k - 1); w <= Math.min(bz - 1, k + 1); w++) for (let v = Math.max(0, j - 1); v <= Math.min(by - 1, j + 1); v++) for (let u = Math.max(0, i - 1); u <= Math.min(bx - 1, i + 1); u++) {
        const b = ((w * by + v) * bx + u) * 4 + c; if (lo[b] < a) a = lo[b]; if (hi[b] > z) z = hi[b];
      }
      // Bytes are on a log curve, so an equal byte range means an equal ratio. Very dark bytes hardly count.
      if (z - Math.max(a, 40) > 48 || (c === 3 && z > thinDust)) ok = 0;
    }
    out[(k * by + j) * bx + i] = ok * 255;
  }
  return out;
}

/** For each 4x4x4 block: 0 if it holds anything, else how many blocks away the nearest full one is. */
export function buildSkip(main: Uint8Array, grid: Vec3): { data: Uint8Array; dims: Vec3 } {
  const [nx, ny, nz] = grid, d = grid.map((v) => Math.ceil(v / BLOCK)) as Vec3, [bx, by, bz] = d;
  const out = new Uint8Array(bx * by * bz).fill(32);
  const mark = (i: number, j: number, k: number) => { if (i >= 0 && j >= 0 && k >= 0 && i < bx && j < by && k < bz) out[(k * by + j) * bx + i] = 0; };
  for (let k = 0; k < nz; k++) for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++) {
    const o = ((k * ny + j) * nx + i) * 4;
    if (!(main[o] | main[o + 1] | main[o + 2] | main[o + 3])) continue;
    // Detail bends lookups by up to two cells, so a full cell also claims the block next door.
    for (const di of [-2, 2]) for (const dj of [-2, 2]) for (const dk of [-2, 2]) mark((i + di) >> 2, (j + dj) >> 2, (k + dk) >> 2);
  }
  // Exact Chebyshev distance (diagonals count as one) in two passes over the 26 neighbors.
  const pass = (dir: 1 | -1) => {
    const near: Vec3[] = [];
    for (let k = -1; k <= 1; k++) for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) if ((k * 9 + j * 3 + i) * dir < 0) near.push([i, j, k]);
    for (let q = 0; q < out.length; q++) {
      const o = dir > 0 ? q : out.length - 1 - q, i = o % bx, j = ((o - i) / bx) % by, k = Math.floor(o / (bx * by));
      if (!out[o]) continue;
      for (const [a, b, c] of near) {
        const x = i + a, y = j + b, z = k + c;
        if (x >= 0 && y >= 0 && z >= 0 && x < bx && y < by && z < bz) out[o] = Math.min(out[o], out[(z * by + y) * bx + x] + 1);
      }
    }
  };
  pass(1); pass(-1);
  return { data: out, dims: d };
}

let noiseTex: Data3DTexture | null = null;
/** Repeating 48-cube smooth noise in four channels, made once and shared by every volume. */
function sharedNoise(): Data3DTexture {
  if (noiseTex) return noiseTex;
  const N = 48, out = new Uint8Array(N * N * N * 4);
  let s = 1847;
  const rand = () => { s = (s + 0x6d2b79f5) | 0; let t = Math.imul(s ^ (s >>> 15), 1 | s); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
  const acc = new Float32Array(N * N * N * 4);
  for (const [cells, amp] of [[6, 1], [12, 0.55], [24, 0.3]]) {
    const lat = Float32Array.from({ length: cells ** 3 * 4 }, () => rand() * 2 - 1);
    const at = (i: number, j: number, k: number, c: number) => lat[(((k % cells) * cells + (j % cells)) * cells + (i % cells)) * 4 + c];
    const ease = (f: number) => f * f * (3 - 2 * f);
    for (let k = 0; k < N; k++) for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) {
      const x = i / N * cells, y = j / N * cells, z = k / N * cells, a = x | 0, b = y | 0, c = z | 0;
      const u = ease(x - a), v = ease(y - b), w = ease(z - c), o = ((k * N + j) * N + i) * 4;
      for (let q = 0; q < 4; q++) {
        const f = (kk: number) => { const l = at(a, b, kk, q) * (1 - u) + at(a + 1, b, kk, q) * u, h = at(a, b + 1, kk, q) * (1 - u) + at(a + 1, b + 1, kk, q) * u; return l * (1 - v) + h * v; };
        acc[o + q] += amp * (f(c) * (1 - w) + f(c + 1) * w);
      }
    }
  }
  for (let i = 0; i < acc.length; i++) out[i] = Math.max(0, Math.min(255, Math.round((acc[i] * 0.62 + 0.5) * 255)));
  noiseTex = tex3(out, [N, N, N], RGBAFormat);
  noiseTex.wrapS = noiseTex.wrapT = noiseTex.wrapR = RepeatWrapping;
  return noiseTex;
}

async function inflate(b: Uint8Array): Promise<Uint8Array> {
  const s = new Blob([b as BlobPart]).stream().pipeThrough(new DecompressionStream('deflate'));
  return new Uint8Array(await new Response(s).arrayBuffer());
}

export class GasVolume extends Mesh<BoxGeometry, ShaderMaterial> {
  readonly header: GasInfo;
  private readonly starMats: ShaderMaterial[] = [];
  private readonly inv = new Matrix4();

  static async load(url: string): Promise<GasVolume> {
    const r = await fetch(url);
    if (!r.ok) throw new Error(`Could not load ${url} (${r.status})`);
    return GasVolume.from(new Uint8Array(await r.arrayBuffer()));
  }
  static async from(bytes: Uint8Array): Promise<GasVolume> {
    const { header, grids } = await unpack(bytes, inflate), { info, main, light } = readGas(header, grids);
    return new GasVolume(info, main, light);
  }

  constructor(h: GasInfo, main: Uint8Array, light: Uint8Array) {
    const skip = buildSkip(main, h.grid), voxel = 2 / Math.max(...h.grid);
    // Thin = a long step through it hides under 6 percent of the light behind.
    const haze = buildHaze(main, h.grid, encodeByte(0.06 / (3 * voxel), h.dustMax));
    // GPUs have no 3-byte texture format worth using, so pad the light grid to four.
    const rgba = new Uint8Array(light.length / 3 * 4);
    for (let i = 0, o = 0; i < light.length; i += 3, o += 4) { rgba[o] = light[i]; rgba[o + 1] = light[i + 1]; rgba[o + 2] = light[i + 2]; rgba[o + 3] = 255; }
    super(new BoxGeometry(2, 2, 2), new ShaderMaterial({
      glslVersion: GLSL3, vertexShader: gasVertex, fragmentShader: gasFragment,
      side: BackSide, transparent: true, depthWrite: false, depthTest: false,
      blending: CustomBlending, blendSrc: OneFactor, blendDst: OneMinusSrcAlphaFactor,
      uniforms: {
        uMain: { value: tex3(main, h.grid, RGBAFormat) }, uLight: { value: tex3(rgba, h.lightGrid, RGBAFormat) },
        uSkip: { value: tex3(skip.data, skip.dims, RedFormat, false) }, uHaze: { value: tex3(haze, skip.dims, RedFormat) }, uNoise: { value: sharedNoise() },
        uHalf: { value: new Vector3(...h.half) }, uEmitMax: { value: new Vector3(...h.emitMax) },
        uDustMax: { value: h.dustMax }, uLightMax: { value: h.lightMax },
        uVoxel: { value: voxel }, uSkipCell: { value: voxel * BLOCK },
        uDensity: { value: h.look.density }, uExposure: { value: h.look.exposure }, uScatter: { value: h.look.scatter ?? 1 },
        uDetail: { value: h.look.detail }, uDetailScale: { value: h.look.detailScale },
        uStep: { value: 0.9 }, uPixel: { value: 0.001 }, uFrame: { value: 0 }, uMaxSteps: { value: 512 },
        uEye: { value: new Vector3() }, uPalette: { value: new Matrix3() },
      },
    }));
    this.header = h; this.name = `gas|${h.id}`; this.frustumCulled = false;
    this.raycast = () => {};
    this.setPalette(h.look.palette);
  }

  /** Any palette in the file, by name. Re-coloring needs no new bake. */
  setPalette(name: string): void {
    const p = this.header.palettes[name];
    if (!p) throw new Error(`No palette "${name}" in ${this.header.id}`);
    (this.material.uniforms.uPalette.value as Matrix3).set(p[0][0], p[1][0], p[2][0], p[0][1], p[1][1], p[2][1], p[0][2], p[1][2], p[2][2]);
  }
  set(k: 'exposure' | 'density' | 'scatter' | 'detail' | 'step' | 'frame', v: number): void {
    this.material.uniforms[`u${k[0].toUpperCase()}${k.slice(1)}`].value = v;
  }
  get(k: 'exposure' | 'density' | 'scatter' | 'detail'): number { return this.material.uniforms[`u${k[0].toUpperCase()}${k.slice(1)}`].value as number; }

  /** `heightPx` is the height of the buffer the gas is drawn into. */
  update(camera: PerspectiveCamera, heightPx: number, fullHeightPx = heightPx): void {
    this.updateWorldMatrix(true, false);
    (this.material.uniforms.uEye.value as Vector3).setFromMatrixPosition(camera.matrixWorld).applyMatrix4(this.inv.copy(this.matrixWorld).invert());
    const perUnit = 2 * Math.tan((camera.fov * Math.PI) / 360);
    this.material.uniforms.uPixel.value = perUnit / heightPx;
    for (const m of this.starMats) m.uniforms.uSizePx.value = fullHeightPx / 1000;
  }

  /** Points that share this volume's dust, so gas in front dims and reddens them. Same local space. */
  makeStars(stars: GasStar[]): Points<BufferGeometry, ShaderMaterial> {
    const u = this.material.uniforms, g = new BufferGeometry();
    g.setAttribute('position', new BufferAttribute(Float32Array.from(stars.flatMap((s) => s.pos)), 3));
    g.setAttribute('aColor', new BufferAttribute(Float32Array.from(stars.flatMap((s) => s.color)), 3));
    g.setAttribute('aSize', new BufferAttribute(Float32Array.from(stars, (s) => s.size), 1));
    const m = new ShaderMaterial({
      glslVersion: GLSL3, vertexShader: starVertex, fragmentShader: starFragment,
      transparent: true, depthWrite: false, depthTest: false, blending: AdditiveBlending,
      // The same uniform objects, so changing the gas changes what the stars see.
      uniforms: { uMain: u.uMain, uLight: u.uLight, uSkip: u.uSkip, uHalf: u.uHalf, uEmitMax: u.uEmitMax, uDustMax: u.uDustMax, uLightMax: u.uLightMax, uVoxel: u.uVoxel, uSkipCell: u.uSkipCell, uDensity: u.uDensity, uEye: u.uEye, uSizePx: { value: 1 }, uDim: { value: 1 } },
    });
    this.starMats.push(m);
    const p = new Points(g, m); p.frustumCulled = false; p.raycast = () => {};
    return p;
  }

  dispose(): void {
    for (const k of ['uMain', 'uLight', 'uSkip', 'uHaze']) (this.material.uniforms[k].value as Data3DTexture).dispose();
    this.geometry.dispose(); this.material.dispose(); this.starMats.forEach((m) => m.dispose());
  }
}
