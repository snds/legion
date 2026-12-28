// Draws a gas scene: gas into its own smaller buffer, then background, gas, bloom, stars, tone map.
// Gas is soft, so it can be drawn at half size while moving. Stars and everything else stay sharp.
import {
  AddEquation, CustomBlending, HalfFloatType, LinearFilter, Mesh, OneFactor, OneMinusSrcAlphaFactor, OrthographicCamera, PerspectiveCamera,
  PlaneGeometry, Scene, ShaderMaterial, Vector2, WebGLRenderTarget, WebGLRenderer, NoBlending, GLSL3,
} from 'three';
import { UnrealBloomPass } from 'three/examples/jsm/postprocessing/UnrealBloomPass.js';
import type { GasVolume } from './gas-volume';

export const QUALITY = {
  low: { step: 1.6, moving: 0.4, still: 0.6 },
  medium: { step: 1.0, moving: 0.5, still: 0.8 },
  high: { step: 0.7, moving: 0.66, still: 1.0 },
} as const;
export type Quality = keyof typeof QUALITY;
const SETTLE_FRAMES = 24; // when nothing moves, average this many frames, then stop drawing gas

const quadVert = /* glsl */ `out vec2 vUv; void main() { vUv = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }`;

export class GasPipeline {
  quality: Quality = 'medium';
  bloom = 0.35;
  /** Off for speed tests, so every frame is a full moving frame. */
  settle = true;
  private n = 0; private frame = 0; private w = 0; private h = 0; private ratio = 0;
  private readonly rt = () => new WebGLRenderTarget(4, 4, { type: HalfFloatType, minFilter: LinearFilter, magFilter: LinearFilter, depthBuffer: false });
  private readonly gasNow = this.rt(); private gasA = this.rt(); private gasB = this.rt(); private readonly hdr = this.rt();
  private readonly cam = new OrthographicCamera(-1, 1, 1, -1, 0, 1);
  private readonly quad = new Mesh(new PlaneGeometry(2, 2)); private readonly quadScene = new Scene();
  private readonly bloomPass = new UnrealBloomPass(new Vector2(4, 4), 1, 0.5, 0.9);
  private readonly mix: ShaderMaterial; private readonly over: ShaderMaterial; private readonly out: ShaderMaterial;

  constructor(readonly renderer: WebGLRenderer) {
    renderer.autoClear = false;
    this.quad.frustumCulled = false; this.quadScene.add(this.quad);
    const mat = (fragmentShader: string, uniforms: ShaderMaterial['uniforms'], extra = {}) => new ShaderMaterial({ glslVersion: GLSL3, vertexShader: quadVert, fragmentShader, uniforms, depthTest: false, depthWrite: false, blending: NoBlending, ...extra });
    this.mix = mat(`in vec2 vUv; out vec4 o; uniform sampler2D a, b; uniform float k; void main() { o = mix(texture(a, vUv), texture(b, vUv), k); }`, { a: { value: null }, b: { value: null }, k: { value: 1 } });
    // A small tent blur when enlarging hides the grain of the smaller buffer.
    this.over = mat(`in vec2 vUv; out vec4 o; uniform sampler2D t; uniform float soft; void main() { vec2 p = soft / vec2(textureSize(t, 0));
      o = texture(t, vUv) * 0.25 + (texture(t, vUv + vec2(p.x, 0.0)) + texture(t, vUv - vec2(p.x, 0.0)) + texture(t, vUv + vec2(0.0, p.y)) + texture(t, vUv - vec2(0.0, p.y))) * 0.125
        + (texture(t, vUv + p) + texture(t, vUv - p) + texture(t, vUv + vec2(p.x, -p.y)) + texture(t, vUv + vec2(-p.x, p.y))) * 0.0625; }`,
      { t: { value: null }, soft: { value: 1 } }, { transparent: true, blending: CustomBlending, blendEquation: AddEquation, blendSrc: OneFactor, blendDst: OneMinusSrcAlphaFactor });
    // Filmic curve (Hable-style shoulder through ACES fit), then sRGB, then a hair of dither against banding.
    this.out = mat(`in vec2 vUv; out vec4 o; uniform sampler2D t;
      vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
      void main() { vec3 c = aces(texture(t, vUv).rgb * 0.8);
        c = mix(c * 12.92, 1.055 * pow(max(c, 1e-6), vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c));
        o = vec4(c + (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5) / 255.0, 1.0); }`, { t: { value: null } });
  }

  /** Call when the camera or any setting changed. */
  touch(): void { this.n = 0; }
  get settled(): boolean { return this.settle && this.n >= SETTLE_FRAMES; }

  private pass(m: ShaderMaterial, to: WebGLRenderTarget | null): void { this.quad.material = m; this.renderer.setRenderTarget(to); this.renderer.render(this.quadScene, this.cam); }

  /** `back` = anything behind the gas. `front` = stars and anything that handles its own dimming. */
  render(gas: GasVolume | null, back: Scene, front: Scene, camera: PerspectiveCamera, moving: boolean): void {
    const r = this.renderer, size = r.getDrawingBufferSize(new Vector2()), q = QUALITY[this.quality];
    const ratio = moving || !this.settle ? q.moving : q.still, w = Math.max(2, Math.round(size.x * ratio)), h = Math.max(2, Math.round(size.y * ratio));
    if (size.x !== this.w || size.y !== this.h) { this.w = size.x; this.h = size.y; this.hdr.setSize(size.x, size.y); this.bloomPass.setSize(size.x, size.y); this.n = 0; }
    if (ratio !== this.ratio || this.gasNow.width !== w || this.gasNow.height !== h) { this.ratio = ratio; for (const t of [this.gasNow, this.gasA, this.gasB]) t.setSize(w, h); this.n = 0; }
    if (moving || !this.settle) this.n = 0;

    if (gas && !this.settled) {
      gas.set('step', q.step); gas.set('frame', moving ? 0 : this.frame++ % 64);
      gas.update(camera, h, size.y);
      r.setRenderTarget(this.gasNow); r.setClearColor(0, 0); r.clear();
      // The volume may sit deep in a scene graph; draw just it.
      const parent = gas.parent, s = this.solo; s.add(gas); r.render(s, camera); s.remove(gas); if (parent) parent.add(gas);
      this.mix.uniforms.a.value = this.gasA.texture; this.mix.uniforms.b.value = this.gasNow.texture; this.mix.uniforms.k.value = 1 / (this.n + 1);
      this.pass(this.mix, this.gasB); [this.gasA, this.gasB] = [this.gasB, this.gasA];
      this.n++;
    }
    r.setRenderTarget(this.hdr); r.setClearColor(0, 1); r.clear();
    r.render(back, camera);
    if (gas) { this.over.uniforms.t.value = this.gasA.texture; this.over.uniforms.soft.value = ratio < 1 ? 0.75 : 0; this.pass(this.over, this.hdr); }
    // Bloom before stars: it turns a star's single bright pixels into square patches. Stars carry their own halo.
    if (this.bloom > 0) { this.bloomPass.strength = this.bloom; this.bloomPass.render(r, this.hdr, this.hdr, 0, false); }
    r.setRenderTarget(this.hdr); r.render(front, camera);
    this.out.uniforms.t.value = this.hdr.texture; this.pass(this.out, null);
  }
  private readonly solo = new Scene();
}
