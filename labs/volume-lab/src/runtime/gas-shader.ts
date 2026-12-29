// The one gas shader. It knows nothing about nebulae, disks or remnants: only a baked volume.

/** Shared by the gas pass and by stars, so both see exactly the same dust. */
export const volumeGLSL = /* glsl */ `
  precision highp float;
  precision highp sampler3D;
  uniform sampler3D uMain;      // RGB = three emitters, A = dust, all log-coded
  uniform sampler3D uLight;     // starlight reaching each point, log-coded
  uniform sampler3D uSkip;      // how far it is safe to jump through empty space
  uniform sampler3D uHaze;      // 1 where gas is smooth and thin. Blended between blocks, or their edges show as lines
  uniform vec3  uHalf;          // half-size of the box, in volume units
  uniform vec3  uEmitMax;
  uniform float uDustMax;
  uniform float uLightMax;
  uniform float uVoxel;
  uniform float uSkipCell;
  uniform float uDensity;       // artist control: dust thickness
  const vec3 DUST_RGB = vec3(0.76, 1.0, 1.32); // dust removes blue first; same numbers as the baker
  const float LOG_K = 5.545177;  // ln(1 + 255)

  vec3  unlog3(vec3 b, vec3 m)   { return m * (exp(b * LOG_K) - 1.0) / 255.0; }
  float unlog1(float b, float m) { return m * (exp(b * LOG_K) - 1.0) / 255.0; }
  vec3  toUvw(vec3 p)            { return p / uHalf * 0.5 + 0.5; }

  // Where a ray enters and leaves the box. Entry is clamped to 0, so the camera can be inside.
  vec2 boxSpan(vec3 ro, vec3 rd) {
    vec3 inv = 1.0 / rd, a = (-uHalf - ro) * inv, b = (uHalf - ro) * inv;
    vec3 lo = min(a, b), hi = max(a, b);
    return vec2(max(max(lo.x, max(lo.y, lo.z)), 0.0), min(hi.x, min(hi.y, hi.z)));
  }
`;

export const gasVertex = /* glsl */ `
  uniform vec3 uHalf;
  out vec3 vLocal;
  void main() {
    vLocal = position * uHalf;
    gl_Position = projectionMatrix * modelViewMatrix * vec4(vLocal, 1.0);
  }
`;

export const gasFragment = /* glsl */ `
  ${volumeGLSL}
  precision highp int;
  uniform sampler3D uNoise;     // small repeating noise, for detail finer than the bake
  uniform vec3  uEye;           // camera, in volume units
  uniform mat3  uPalette;       // one color per emitter
  uniform float uExposure;
  uniform float uScatter;
  uniform float uDetail;
  uniform float uDetailScale;
  uniform float uStep;          // step length, in cells
  uniform float uPixel;         // width of one pixel at distance 1
  uniform float uFrame;
  uniform int   uMaxSteps;
  in vec3 vLocal;
  out vec4 outColor;

  float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }

  void main() {
    vec3 rd = normalize(vLocal - uEye);
    rd += vec3(equal(rd, vec3(0.0))) * 1e-6;
    vec2 span = boxSpan(uEye, rd);
    if (span.y <= span.x) { outColor = vec4(0.0); return; }

    // A different start offset per pixel (and per frame) turns banding into fine grain that averages out.
    float jitter = fract(ign(gl_FragCoord.xy) + uFrame * 0.61803399);
    float t = span.x;
    vec3 L = vec3(0.0), T = vec3(1.0);
    bool first = true;

    for (int i = 0; i < uMaxSteps; i++) {
      if (t >= span.y) break;
      vec3 p = uEye + rd * t, uvw = toUvw(p);

      float jump = texture(uSkip, uvw).r * 255.0;
      // One block less than measured, because the ray may already be at the near edge of its own block.
      if (jump > 0.5) { t += max((jump - 1.0) * uSkipCell, uVoxel * 2.0); first = true; continue; }

      // Never finer than a pixel can show, so distant gas costs less on its own.
      float haze = smoothstep(0.5, 1.0, texture(uHaze, uvw).r); // still 0 at the edge of a haze block
      float dt = max(uVoxel * mix(uStep, 3.0, haze), t * uPixel * 0.8);
      if (first) { t += dt * jitter; first = false; p = uEye + rd * t; uvw = toUvw(p); }

      // Detail fades out once it would be smaller than a pixel.
      float fade = (1.0 - haze) * uDetail * (1.0 - smoothstep(0.25, 1.0, t * uPixel * uDetailScale * 10.0));
      vec4 n = vec4(0.5), n2 = vec4(0.5);
      if (fade > 0.01) {
        n  = texture(uNoise, p * uDetailScale * 0.125);
        n2 = texture(uNoise, p * uDetailScale * 0.41 + n.yzx * 0.35);
        uvw += (n2.xyz - 0.5) * fade * uVoxel * 3.2 / uHalf;   // bend the bake by about a cell
        // A finer layer that only exists up close, so a near view does not turn to blur.
        float near = fade * (1.0 - smoothstep(0.25, 1.0, t * uPixel * uDetailScale * 45.0));
        if (near > 0.01) {
          vec4 n3 = texture(uNoise, p * uDetailScale * 1.7 + n2.zxy * 0.4);
          uvw += (n3.xyz - 0.5) * near * uVoxel * 1.6 / uHalf;
          n2.w += (n3.w - 0.5) * near * 0.9; n.w += (n3.x - 0.5) * near * 1.2;
        }
      }
      vec4 m = texture(uMain, uvw);
      if (m.r + m.g + m.b + m.a > 0.004) {
        // Thin threads: bright where the noise crosses its middle value.
        float thread = exp(-70.0 * (n2.w - 0.5) * (n2.w - 0.5));
        float k = mix(1.0, 0.5 + 0.6 * thread + 0.5 * n.w, min(fade * 1.4, 1.0));
        float dust = unlog1(m.a, uDustMax) * uDensity * k;
        vec3 glow = uPalette * unlog3(m.rgb, uEmitMax) * k * uExposure;
        vec3 lit = unlog3(texture(uLight, uvw).rgb, vec3(uLightMax)) * dust * DUST_RGB * uScatter; // dust also scatters blue best
        vec3 ext = dust * DUST_RGB, tr = exp(-ext * dt);
        // Exact for a step of constant gas: light made inside it, partly dimmed by its own dust.
        L += T * (glow + lit) * mix(vec3(dt), (1.0 - tr) / max(ext, 1e-5), step(1e-4, ext));
        T *= tr;
        if (max(T.r, max(T.g, T.b)) < 0.004) { T = vec3(0.0); break; }
      }
      t += dt;
    }
    outColor = vec4(L, 1.0 - dot(T, vec3(0.3333)));
  }
`;

// Stars check the gas once each, not once per pixel, so thousands are cheap.
export const starVertex = /* glsl */ `
  ${volumeGLSL}
  uniform vec3 uEye;
  uniform float uSizePx;
  uniform float uDim;           // 1 = gas hides stars, 0 = off
  in vec3 aColor;
  in float aSize;
  out vec3 vColor;
  out float vSize;
  void main() {
    gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
    vec3 d = position - uEye; float len = length(d); d /= max(len, 1e-5);
    vec2 span = boxSpan(uEye, d + vec3(equal(d, vec3(0.0))) * 1e-6);
    span.y = min(span.y, len - 0.012);          // stop just short of the star itself
    float tau = 0.0;
    if (span.y > span.x && uDim > 0.0) {
      float dt = (span.y - span.x) / 72.0;
      for (int i = 0; i < 72; i++)
        tau += unlog1(texture(uMain, toUvw(uEye + d * (span.x + (float(i) + 0.5) * dt))).a, uDustMax) * dt;
    }
    vColor = aColor * exp(-tau * uDensity * uDim * DUST_RGB);
    vSize = aSize;
    gl_PointSize = clamp(aSize * uSizePx, 1.5, 220.0);
    if (max(vColor.r, max(vColor.g, vColor.b)) < 0.002) gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
  }
`;

export const starFragment = /* glsl */ `
  precision highp float;
  in vec3 vColor;
  in float vSize;
  out vec4 outColor;
  void main() {
    vec2 q = gl_PointCoord * 2.0 - 1.0; float r2 = dot(q, q);
    if (r2 > 1.0) discard;
    float core = exp(-r2 * 26.0) * 1.6;
    float halo = (exp(-r2 * 5.0) * 0.07 + exp(-r2 * 13.0) * 0.18) * smoothstep(12.0, 40.0, vSize);
    outColor = vec4(vColor * (core + halo) * (1.0 - r2), 1.0);
  }
`;
