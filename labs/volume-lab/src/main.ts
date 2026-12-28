import { Group, NoToneMapping, PerspectiveCamera, Points, Scene, Vector3, WebGLRenderer } from 'three';
import { createNebula, type NebulaHandle } from '../../../src/render/nebula/nebula';
import { WU_PER_PC } from '../../../src/core/metrics';
import { GasVolume, type GasStar, type Vec3 } from './runtime/gas-volume';
import { GasPipeline, type Quality } from './runtime/pipeline';

const $ = <T extends HTMLElement>(id: string) => document.getElementById(id) as T;
const canvas = $<HTMLCanvasElement>('view'), q = new URLSearchParams(location.search);
const renderer = new WebGLRenderer({ canvas, antialias: false, powerPreference: 'high-performance', preserveDrawingBuffer: q.has('shot') });
renderer.toneMapping = NoToneMapping;
renderer.setPixelRatio(Math.min(devicePixelRatio, Number(q.get('dpr') ?? 2)));
const camera = new PerspectiveCamera(32, 1, 0.002, 100), pipe = new GasPipeline(renderer);
const back = new Scene(), front = new Scene();

let gas: GasVolume | null = null, stars: Points | null = null, shells: NebulaHandle | null = null, shellBox: Group | null = null;
let method = q.get('method') === 'shells' ? 'shells' : 'baked', palette = q.get('palette') ?? '';
// Phones and tablets start on low; anyone can change it.
pipe.quality = (q.get('quality') as Quality) ?? (matchMedia('(pointer: coarse)').matches ? 'low' : 'medium');
const view = { yaw: 0, pitch: 0, dist: 3, target: new Vector3() };
let lastMove = 0, dirty = true;
const touch = () => { dirty = true; pipe.touch(); };
const moved = () => { lastMove = performance.now(); touch(); };

// The same sky for every object and both methods: colors follow real star temperatures.
function sky(): GasStar[] {
  let s = 4242; const r = () => { s = (s + 0x6d2b79f5) | 0; let t = Math.imul(s ^ (s >>> 15), 1 | s); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
  const tint: Vec3[] = [[0.62, 0.75, 1], [0.82, 0.89, 1], [1, 0.96, 0.9], [1, 0.84, 0.64], [1, 0.68, 0.42]], out: GasStar[] = [];
  for (let i = 0; i < 5200; i++) {
    const u = r() * 2 - 1, a = r() * Math.PI * 2, c = Math.sqrt(1 - u * u), near = i < 500, d = near ? 0.25 + 1.2 * r() : 6 + 8 * r();
    const b = 0.05 * Math.pow(r() + 0.004, -0.85), k = tint[Math.min(4, (r() * 5) | 0)], m = Math.min(b, 3.5);
    out.push({ pos: [c * Math.cos(a) * d, u * d, c * Math.sin(a) * d], color: [k[0] * m, k[1] * m, k[2] * m], size: 7 + 9 * Math.min(1, m) + 5 * Math.max(0, m - 1) });
  }
  return out;
}

async function show(id: string): Promise<void> {
  $('msg').textContent = 'Loading'; $('msg').classList.remove('hidden');
  const next = await GasVolume.load(`./volumes/${id}.gvol`);
  gas?.dispose(); front.clear(); back.clear(); shells?.dispose();
  gas = next; const h = gas.header;
  front.add(stars = gas.makeStars([...sky(), ...h.lights.filter((l) => l.show).map((l) => ({ pos: l.pos, color: l.color.map((v) => v * 2.6) as Vec3, size: 46 * l.size }))]));
  // Legion's current method, given the same size and the same colors, so only the method differs.
  const p = h.palettes.natural, hex = (c: Vec3) => (Math.round(c[0] * 255) << 16) | (Math.round(c[1] * 255) << 8) | Math.round(c[2] * 255);
  shells = createNebula({ galPosPc: { x: 0, y: 0, z: 0 }, radiusPc: h.sizePc / 2 * 0.8, shellCount: 7, seed: h.id, colorMix: { halpha: hex(p[0]), oiii: hex(p[1]) } });
  shells.setPresence(1);
  shellBox = new Group(); shellBox.add(shells.group); shellBox.scale.set(h.half[0], h.half[1], h.half[2]).multiplyScalar(2 / (h.sizePc * WU_PER_PC)); back.add(shellBox);
  const v = h.look.view, num = (k: string, d: number) => (q.has(k) ? Number(q.get(k)) : d);
  view.yaw = num('yaw', v.yaw); view.pitch = num('pitch', v.pitch); view.dist = num('dist', v.dist); camera.fov = v.fov;
  view.target.set(...(v.target ?? [0, 0, 0])); if (q.has('target')) view.target.fromArray(q.get('target')!.split(',').map(Number));
  $('name').textContent = h.name; $('note').textContent = h.note; $('credit').textContent = h.credit ? `Shape: ${h.credit.split('. http')[0]}` : '';
  for (const k of ['exposure', 'density', 'detail'] as const) { if (q.has(k)) gas.set(k, Number(q.get(k))); slider(k, gas.get(k)); }
  $<HTMLSelectElement>('object').value = id;
  const hasGlow = h.emitMax.some((m) => m > 0); $('palette').classList.toggle('hidden', !hasGlow);
  setPalette(palette || h.look.palette); setMethod(method); $('msg').classList.add('hidden'); resize();
}
const press = (id: string, v: string) => document.querySelectorAll<HTMLButtonElement>(`#${id} button`).forEach((b) => b.setAttribute('aria-pressed', String(b.dataset.v === v)));
function setPalette(v: string) { gas?.setPalette(v); press('palette', v); touch(); }
function setMethod(v: string) {
  method = v; press('method', v);
  if (shellBox) shellBox.visible = v === 'shells';
  if (stars) (stars.material as never as { uniforms: { uDim: { value: number } } }).uniforms.uDim.value = v === 'shells' ? 0 : 1;
  touch();
}
function slider(k: string, v: number) { const i = $<HTMLInputElement>(k); i.value = String(v); i.previousElementSibling!.textContent = v.toFixed(2); }

function resize() { const w = innerWidth, h = innerHeight; renderer.setSize(w, h, false); camera.aspect = w / h; camera.updateProjectionMatrix(); touch(); }
function place() {
  const fit = Math.max(1, 0.95 / camera.aspect); // step back on tall, narrow screens
  const c = Math.cos(view.pitch);
  camera.position.set(Math.sin(view.yaw) * c, Math.sin(view.pitch), Math.cos(view.yaw) * c).multiplyScalar(view.dist * fit).add(view.target);
  camera.lookAt(view.target); camera.updateMatrixWorld();
}
function draw(moving: boolean) { place(); if (gas) { gas.update(camera, renderer.domElement.height); pipe.render(method === 'baked' ? gas : null, back, front, camera, moving); } }

// Frame times are measured, not guessed. "Turning" is the cost that matters in a game.
const times: number[] = []; let prev = 0, tick = 0;
function loop(now: number) {
  requestAnimationFrame(loop);
  const moving = now - lastMove < 170;
  if (moving) { if (prev) { times.push(now - prev); if (times.length > 60) times.shift(); } prev = now; } else prev = 0;
  if (dirty || moving || !pipe.settled) { draw(moving); dirty = false; }
  if (gas && tick++ % 20 === 0) {
    const m = times.length > 10 ? [...times].sort((a, b) => a - b)[times.length >> 1] : 0;
    $('stats').textContent = `${gas.header.grid.join(' × ')} cells${m ? `, ${Math.round(1000 / m)} frames per second while moving` : ''}`;
  }
}

const ptr = new Map<number, [number, number]>(); let pinch = 0;
canvas.addEventListener('pointerdown', (e) => { canvas.setPointerCapture(e.pointerId); ptr.set(e.pointerId, [e.clientX, e.clientY]); pinch = 0; });
canvas.addEventListener('pointermove', (e) => {
  const p = ptr.get(e.pointerId); if (!p) return;
  if (ptr.size === 1) { view.yaw -= (e.clientX - p[0]) * 0.006; view.pitch = Math.max(-1.5, Math.min(1.5, view.pitch + (e.clientY - p[1]) * 0.006)); }
  ptr.set(e.pointerId, [e.clientX, e.clientY]);
  if (ptr.size === 2) { const [a, b] = [...ptr.values()], d = Math.hypot(a[0] - b[0], a[1] - b[1]); if (pinch) zoom(pinch / d); pinch = d; }
  moved();
});
for (const n of ['pointerup', 'pointercancel']) canvas.addEventListener(n, (e) => { ptr.delete((e as PointerEvent).pointerId); pinch = 0; });
const zoom = (f: number) => { view.dist = Math.max(0.05, Math.min(9, view.dist * f)); moved(); };
canvas.addEventListener('wheel', (e) => { e.preventDefault(); zoom(Math.exp(e.deltaY * 0.0012)); }, { passive: false });
canvas.addEventListener('keydown', (e) => {
  const k = e.key; if (k === 'ArrowLeft') view.yaw -= 0.06; else if (k === 'ArrowRight') view.yaw += 0.06; else if (k === 'ArrowUp') view.pitch = Math.min(1.5, view.pitch + 0.06);
  else if (k === 'ArrowDown') view.pitch = Math.max(-1.5, view.pitch - 0.06); else if (k === '+' || k === '=') view.dist = Math.max(0.05, view.dist * 0.93); else if (k === '-') view.dist = Math.min(9, view.dist * 1.07); else return;
  e.preventDefault(); moved();
});
addEventListener('resize', resize);
const seg = (id: string, f: (v: string) => void) => $(id).addEventListener('click', (e) => { const v = (e.target as HTMLElement).dataset.v; if (v) f(v); });
seg('method', setMethod); seg('palette', (v) => { palette = v; setPalette(v); }); seg('quality', (v) => { pipe.quality = v as Quality; press('quality', v); touch(); });
for (const k of ['exposure', 'density', 'detail'] as const) $(k).addEventListener('input', (e) => { const v = Number((e.target as HTMLInputElement).value); gas?.set(k, v); slider(k, v); touch(); });
press('quality', pipe.quality);
if (innerWidth <= 640) $<HTMLDetailsElement>('panel').open = false;
if (q.has('shot')) { $('panel').classList.add('hidden'); $('title').classList.add('hidden'); }

const fail = (e: unknown) => { $('msg').classList.remove('hidden'); $('msg').textContent = `Could not open this object. ${e instanceof Error ? e.message : e}`; console.error(e); };
(async () => {
  const r = await fetch('./volumes/index.json'); if (!r.ok) throw new Error('No baked objects found. Run "npm run volumes:bake" first.');
  const list = (await r.json()) as { id: string; name: string }[], sel = $<HTMLSelectElement>('object');
  for (const o of list) sel.add(new Option(o.name, o.id));
  sel.addEventListener('change', () => { palette = ''; show(sel.value).catch(fail); });
  await show(list.some((o) => o.id === q.get('object')) ? q.get('object')! : list[0].id);
  // For scripted stills and speed tests.
  Object.assign(window, { volumeLab: {
    ready: true, view, pipe, renderer, gas: () => gas, show, setMethod, setPalette,
    still(frames = 1) { pipe.touch(); for (let i = 0; i < frames; i++) draw(false); },
    /** Median and worst milliseconds per frame over a full turn, waiting for the GPU each time. */
    speed(frames = 60, dist = view.dist) {
      const gl = renderer.getContext(), px = new Uint8Array(4), t: number[] = [], y0 = view.yaw, d0 = view.dist; view.dist = dist;
      for (let i = 0; i < frames + 5; i++) { view.yaw = y0 + (i / frames) * Math.PI * 2; const a = performance.now(); draw(true); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, px); if (i >= 5) t.push(performance.now() - a); }
      view.yaw = y0; view.dist = d0; touch(); t.sort((a, b) => a - b);
      return { median: t[t.length >> 1], p95: t[Math.floor(t.length * 0.95)], worst: t[t.length - 1], size: [renderer.domElement.width, renderer.domElement.height] };
    },
  } });
  if (!q.has('shot')) requestAnimationFrame(loop);
})().catch(fail);
