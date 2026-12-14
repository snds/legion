// World Engine regional erosion: the GPU kernels of one erosion step, one thread per cell.
// They mirror the gpu_shaped path of core/src/erosion.cpp (the tested CPU mirror), stage for
// stage, in float32: Metal has no doubles. Each kernel reads one buffer and writes another
// (Jacobi), so the host ping-pongs buffers between passes and repeats a pass until Flag[0]
// stays 0 (fills, slope limit) or every pointer has reached its root (pointer jumping).
//
// One step, in dispatch order (host side: scripts/check-erosion-shader.py today, Unreal next):
//   UpliftCS                                  H += uplift dt (interior)
//   FillInitCS, FillJumpCS* , FillSeedCS      warm start: cells already draining keep H
//   FillPassCS* (or FillTileCS*, 2D groups)   basin fill W (Planchon-Darboux, from above)
//   ReceiverCS                                stochastic receiver on W, slope^2-weighted
//   LakeCS                                    lake flags, or sediment fill H = max(H, W)
//   AreaInitCS, AreaCopyCS + AreaJumpCS*      drainage counts by pointer doubling (atomics)
//   IncisionInitCS, IncisionJumpCS*, IncisionFinishCS   implicit stream power, affine maps
//   DiffusionCS*                              linear diffusion sub-steps
//   LimitPassCS* (or LimitTileCS*)            slope limit over 16 neighbours to a fixed point
//   glacial phase, after incision:
//   GlacierBedCS, then per iteration GlacierResetCS, GlacierDiffCS, GlacierStepCS (Ice -> Ice2)
//   GlacierUpsampleCS, GlacierErodeCS
// (* = repeated).
//
// glslang compiles this for the cloud check (-D: HLSL); Unreal compiles the same source with DXC.

// Step constants ($Globals): order and types fixed, the host packs them as 4-byte words.
uint N;            // Cells per side.
uint Step;         // Step index (hashed into the receiver choice).
uint Seed;
uint Lakes;        // 1: closed basins stay lakes (glacial phase); 0: sediment fills them.
float Dx;          // Cell size, m.
float Drop;        // Fill drop per cell, m.
float UpliftDt;    // dt, years (uplift rate buffer is m/yr).
float KDt;         // Erodibility times dt.
float AreaExp;     // m.
float Critical;    // tan(critical slope).
float DiffC;       // Diffusivity dt / substeps / dx^2.
float TrunkIce;     // >0: only ice thicker than this (smooth from half) erodes (Params::trunk_ice_m).
uint NC;           // Ice grid cells per side (N / C).
uint C;            // Ice grid coarsening.
float Ela;         // Equilibrium-line altitude, m.
float KgDt;        // Glacial erodibility times dt.

RWStructuredBuffer<float> H;        // Bedrock height (in/out).
RWStructuredBuffer<float> H2;       // Ping-pong partner of H.
RWStructuredBuffer<float> W;        // Fill surface.
RWStructuredBuffer<float> W2;
RWStructuredBuffer<int> Anc;        // Next cell on the path (-1: path ends).
RWStructuredBuffer<int> Anc2;
RWStructuredBuffer<uint> Ok;        // Fill warm start: the path drains to the edge.
RWStructuredBuffer<uint> Ok2;
RWStructuredBuffer<int> Rcv;        // Receiver (itself: root).
RWStructuredBuffer<float> RDist;    // Distance to the receiver, m.
RWStructuredBuffer<uint> Lake;      // 1: lake cell this step.
RWStructuredBuffer<uint> Cnt;       // Upstream cell counts.
RWStructuredBuffer<uint> Cnt2;
RWStructuredBuffer<float> Al;       // Affine maps h' = Al h'(Anc) + Be.
RWStructuredBuffer<float> Be;
RWStructuredBuffer<float> Al2;
RWStructuredBuffer<float> Be2;
RWStructuredBuffer<float> Uplift;   // m/yr.
RWStructuredBuffer<float> Erod;     // Erodibility factor.
RWStructuredBuffer<float> Strength; // Critical-slope factor.
RWStructuredBuffer<uint> Flag;      // [0]: something changed this pass.
RWStructuredBuffer<uint> Inflow;    // Cells of drainage flowing in from outside (two-scale bake).
RWStructuredBuffer<float> Bed;      // Ice grid: block-mean bed.
RWStructuredBuffer<float> Ice;      // Ice grid: thickness (warm-started across steps).
RWStructuredBuffer<float> Ice2;
RWStructuredBuffer<float> IceD;     // Ice grid: diffusivity.
RWStructuredBuffer<float> IceU;     // Ice grid: sliding speed, m/yr.
RWStructuredBuffer<uint> DMax;      // [0]: largest diffusivity this iteration (float bits).
RWStructuredBuffer<float> Slide;    // Fine grid: sliding speed.
RWStructuredBuffer<float> IceF;     // Fine grid: ice thickness.

static const int OX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
static const int OY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
static const float SQRT2 = 1.41421356237f;

bool IsEdge(uint x, uint y) { return x == 0 || y == 0 || x == N - 1 || y == N - 1; }
float StepLen(int k) { return (k & 1) ? Dx * SQRT2 : Dx; }

// Hash identical to the C++ mix(): uint arithmetic wraps the same way.
uint Mix(uint a, uint b, uint c, uint d) {
  uint v = a * 374761393u + b * 668265263u + c * 2246822519u + d * 3266489917u;
  v = (v ^ (v >> 13)) * 1274126177u;
  return v ^ (v >> 16);
}
float Unit01(uint a, uint b, uint c, uint d) { return float(Mix(a, b, c, d) & 0xffffffu) / 16777216.0f; }

#define CELL(id)                                \
  const uint i = id.x;                          \
  if (i >= N * N) return;                       \
  const uint x = i % N, y = i / N;

[numthreads(64, 1, 1)] void UpliftCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  if (!IsEdge(x, y)) H[i] = H[i] + Uplift[i] * UpliftDt;
}

// Steepest strictly-lower neighbour (first in neighbour order on ties).
[numthreads(64, 1, 1)] void FillInitCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  if (IsEdge(x, y)) { Anc[i] = -1; Ok[i] = 1; return; }
  int r = -1;
  float low = H[i];
  for (int k = 0; k < 8; ++k) {
    const int j = int(y + OY[k]) * int(N) + int(x + OX[k]);
    if (H[j] < low) { low = H[j]; r = j; }
  }
  Anc[i] = r;
  Ok[i] = r >= 0 ? 1u : 0u;
}

// Ok AND along the path, by pointer jumping (Anc/Ok -> Anc2/Ok2).
[numthreads(64, 1, 1)] void FillJumpCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  const int a = Anc[i];
  if (a < 0) { Anc2[i] = -1; Ok2[i] = Ok[i]; return; }
  Ok2[i] = Ok[i] & Ok[a];
  Anc2[i] = Anc[a];
  if (Anc[a] >= 0) InterlockedOr(Flag[0], 1u);
}

[numthreads(64, 1, 1)] void FillSeedCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  W[i] = Ok[i] != 0 ? H[i] : 1e30f;
}

// One Planchon-Darboux pass (W -> W2): keep H if some neighbour is lower than H, else the
// lowest neighbour plus the drop; never rise.
[numthreads(64, 1, 1)] void FillPassCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  const float wi = W[i];
  if (IsEdge(x, y)) { W2[i] = wi; return; }
  float low = 3.0e38f, best = 3.0e38f;
  for (int k = 0; k < 8; ++k) {
    const float wj = W[int(y + OY[k]) * int(N) + int(x + OX[k])];
    low = min(low, wj);
    best = min(best, wj + Drop * ((k & 1) ? SQRT2 : 1.0f));
  }
  const float target = H[i] > low ? H[i] : best;
  if (target < wi) {
    W2[i] = target;
    InterlockedOr(Flag[0], 1u);
  } else {
    W2[i] = wi;
  }
}

// Receiver: a downslope neighbour on W, picked by hash with weight slope^2.
[numthreads(64, 1, 1)] void ReceiverCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  Rcv[i] = int(i);
  RDist[i] = Dx;
  if (IsEdge(x, y)) return;
  float w[8];
  float sum = 0;
  for (int k = 0; k < 8; ++k) {
    const float sl = (W[i] - W[int(y + OY[k]) * int(N) + int(x + OX[k])]) / StepLen(k);
    w[k] = sl > 0 ? sl * sl : 0.0f;
    sum += w[k];
  }
  if (sum <= 0) return;
  float pick = Unit01(i, Step, 7u, Seed) * sum;
  for (int k2 = 0; k2 < 8; ++k2) {
    if (w[k2] <= 0) continue;
    Rcv[i] = int(y + OY[k2]) * int(N) + int(x + OX[k2]);
    RDist[i] = StepLen(k2);
    pick -= w[k2];
    if (pick <= 0) break;
  }
}

[numthreads(64, 1, 1)] void LakeCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  const bool lake = Lakes != 0 && W[i] > H[i];
  Lake[i] = lake ? 1u : 0u;
  if (Lakes == 0) H[i] = max(H[i], W[i]);
}

[numthreads(64, 1, 1)] void AreaInitCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  Cnt[i] = 1 + Inflow[i];
  Anc[i] = Rcv[i] != int(i) ? Rcv[i] : -1;
}

[numthreads(64, 1, 1)] void AreaCopyCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  Cnt2[i] = Cnt[i];
}

// Doubling round: each cell adds its count to its 2^k-th ancestor, then jumps (Cnt -> Cnt2,
// Anc -> Anc2). Integer atomics: the sum cannot depend on thread order.
[numthreads(64, 1, 1)] void AreaJumpCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  const int a = Anc[i];
  if (a < 0) { Anc2[i] = -1; return; }
  InterlockedAdd(Cnt2[a], Cnt[i]);
  Anc2[i] = Anc[a];
  if (Anc[a] >= 0) InterlockedOr(Flag[0], 1u);
}

// h' = (h + f h'_r) / (1 + f) as h' = Al h'(Anc) + Be; a lake cell is a fixed level (its
// water surface), a root keeps its height.
[numthreads(64, 1, 1)] void IncisionInitCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  if (Lake[i] != 0) { Al[i] = 0; Be[i] = W[i]; Anc[i] = -1; return; }
  const int r = Rcv[i];
  if (r == int(i)) { Al[i] = 0; Be[i] = H[i]; Anc[i] = -1; return; }
  const float area = float(Cnt[i]) * Dx * Dx;
  const float f = KDt * Erod[i] * pow(area, AreaExp) / RDist[i];
  Al[i] = f / (1 + f);
  Be[i] = H[i] / (1 + f);
  Anc[i] = r;
}

[numthreads(64, 1, 1)] void IncisionJumpCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  const int a = Anc[i];
  if (a < 0) { Al2[i] = Al[i]; Be2[i] = Be[i]; Anc2[i] = -1; return; }
  Al2[i] = Al[i] * Al[a];
  Be2[i] = Al[i] * Be[a] + Be[i];
  Anc2[i] = Anc[a];
  if (Anc[a] >= 0) InterlockedOr(Flag[0], 1u);
}

// No cell cut below its receiver; lake beds keep their height.
[numthreads(64, 1, 1)] void IncisionFinishCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  if (Lake[i] != 0) return;
  const int r = Rcv[i];
  H[i] = max(Be[i], r != int(i) ? Be[r] : Be[i]);
}

// One diffusion sub-step (H -> H2), edges fixed.
[numthreads(64, 1, 1)] void DiffusionCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  if (IsEdge(x, y)) { H2[i] = H[i]; return; }
  H2[i] = H[i] + DiffC * (H[i - 1] + H[i + 1] + H[i - N] + H[i + N] - 4 * H[i]);
}

static const int KX[16] = {1, 1, 0, -1, -1, -1, 0, 1, 2, 1, -1, -2, -2, -1, 1, 2};
static const int KY[16] = {0, 1, 1, 1, 0, -1, -1, -1, 1, 2, 2, 1, -1, -2, -2, -1};
static const float KD[16] = {1, 1.41421356237f, 1, 1.41421356237f, 1, 1.41421356237f, 1, 1.41421356237f,
                             2.2360679775f, 2.2360679775f, 2.2360679775f, 2.2360679775f,
                             2.2360679775f, 2.2360679775f, 2.2360679775f, 2.2360679775f};

// One slope-limit pass (H -> H2): no cell more than tan(critical) strength above any of its
// 16 neighbours per unit distance.
[numthreads(64, 1, 1)] void LimitPassCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  const float cap = Critical * Strength[i] * Dx;
  float m = H[i];
  for (int k = 0; k < 16; ++k) {
    const int xx = int(x) + KX[k], yy = int(y) + KY[k];
    if (xx < 0 || yy < 0 || xx >= int(N) || yy >= int(N)) continue;
    m = min(m, H[yy * int(N) + xx] + cap * KD[k]);
  }
  if (m < H[i]) InterlockedOr(Flag[0], 1u);
  H2[i] = m;
}

// ---- Glacier: shallow ice on the coarse grid (NC x NC, cell Dx * C) ----------------------
// Glen's law (n = 3) deformation plus sliding u = Cs tau^2 (capped), diffusivity capped where
// the shallow-ice approximation overstates flow on steep beds; explicit steps sized by the
// largest diffusivity, found on the GPU (atomic max on float bits, all values >= 0).
static const float GLEN = 2.0f * 7.6e-17f / 5.0f;
static const float RHO_G = 917.0f * 9.81f;
static const float SLIDING = 1e-9f, MAX_SLIDING = 300.0f, MAX_DIFF = 3e5f;
static const float BETA = 0.007f, MAX_BALANCE = 2.0f;

#define ICE_CELL(id)                            \
  const uint i = id.x;                          \
  if (i >= NC * NC) return;                     \
  const uint x = i % NC, y = i / NC;

bool IceEdge(uint x, uint y) { return x == 0 || y == 0 || x == NC - 1 || y == NC - 1; }

[numthreads(64, 1, 1)] void GlacierBedCS(uint3 id : SV_DispatchThreadID) {
  ICE_CELL(id)
  float sum = 0;
  for (uint j = 0; j < C; ++j)
    for (uint k = 0; k < C; ++k) sum += H[(y * C + j) * N + x * C + k];
  Bed[i] = sum / float(C * C);
}

[numthreads(1, 1, 1)] void GlacierResetCS(uint3 id : SV_DispatchThreadID) { DMax[0] = asuint(1e-9f); }

[numthreads(64, 1, 1)] void GlacierDiffCS(uint3 id : SV_DispatchThreadID) {
  ICE_CELL(id)
  const float h = Ice[i];
  if (h <= 0 || IceEdge(x, y)) { IceD[i] = 0; IceU[i] = 0; return; }
  const float dxc = Dx * float(C);
  const float gx = ((Bed[i + 1] + Ice[i + 1]) - (Bed[i - 1] + Ice[i - 1])) / (2 * dxc);
  const float gy = ((Bed[i + NC] + Ice[i + NC]) - (Bed[i - NC] + Ice[i - NC])) / (2 * dxc);
  const float g2 = gx * gx + gy * gy, grad = sqrt(g2);
  const float tau = RHO_G * h * grad;
  const float u = min(SLIDING * tau * tau, MAX_SLIDING);
  IceU[i] = u;
  const float h2 = h * h;
  const float d = GLEN * RHO_G * RHO_G * RHO_G * (h2 * h2 * h) * g2 + u * h / max(grad, 1e-6f);
  const float dc = min(d, MAX_DIFF);
  IceD[i] = dc;
  InterlockedMax(DMax[0], asuint(dc));
}

[numthreads(64, 1, 1)] void GlacierStepCS(uint3 id : SV_DispatchThreadID) {
  ICE_CELL(id)
  if (IceEdge(x, y)) { Ice2[i] = Ice[i]; return; }
  const float dxc = Dx * float(C);
  const float dt = min(5.0f, 0.2f * dxc * dxc / asfloat(DMax[0]));
  const float si = Bed[i] + Ice[i];
  const uint nb[4] = {i + 1, i - 1, i + NC, i - NC};
  float div = 0;
  for (int k = 0; k < 4; ++k) {
    const uint j = nb[k];
    div += 0.5f * (IceD[i] + IceD[j]) * ((Bed[j] + Ice[j]) - si) / (dxc * dxc);
  }
  const float balance = min(MAX_BALANCE, BETA * (si - Ela));
  Ice2[i] = max(0.0f, Ice[i] + dt * (div + balance));
}

// Back to the fine grid, bilinear (cell centres).
[numthreads(64, 1, 1)] void GlacierUpsampleCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  const float fx = (float(x) + 0.5f) / float(C) - 0.5f, fy = (float(y) + 0.5f) / float(C) - 0.5f;
  const int ix = clamp(int(floor(fx)), 0, int(NC) - 2), iy = clamp(int(floor(fy)), 0, int(NC) - 2);
  const float tx = clamp(fx - ix, 0.0f, 1.0f), ty = clamp(fy - iy, 0.0f, 1.0f);
  const uint a = iy * NC + ix;
  Slide[i] = (1 - ty) * ((1 - tx) * IceU[a] + tx * IceU[a + 1]) + ty * ((1 - tx) * IceU[a + NC] + tx * IceU[a + NC + 1]);
  IceF[i] = (1 - ty) * ((1 - tx) * Ice[a] + tx * Ice[a + 1]) + ty * ((1 - tx) * Ice[a + NC] + tx * Ice[a + NC + 1]);
}

// Erosion by sliding, at most 6 mm/yr, fading to nothing 300 m below the basin's spill level.
[numthreads(64, 1, 1)] void GlacierErodeCS(uint3 id : SV_DispatchThreadID) {
  CELL(id)
  if (IsEdge(x, y)) return;
  const float depth = max(0.0f, W[i] - H[i]);
  const float trunk = TrunkIce > 0.0f ? smoothstep(0.5f * TrunkIce, TrunkIce, IceF[i]) : 1.0f;
  H[i] = H[i] - trunk * min(KgDt * Slide[i], 0.006f * UpliftDt) * max(0.0f, 1.0f - depth / 300.0f);
}

// ---- Tiled forms of the two fixed-point passes ----------------------------------------------
// Fill and slope limit only ever lower a cell, to a value computed from its neighbours, and
// every such value is at or above the answer, so updates may be applied in any order, in
// place: the passes still stop at the same, unique fixed point. A 16 x 16 tile loads its cells
// and a halo into group memory and relaxes up to TILE_ITERS times before writing back, so each
// dispatch carries a change up to a tile across instead of one cell. Halo cells are read from
// W/H as they are (another tile may be writing them; either value is safe). The host repeats a
// dispatch until Flag[0] stays 0.
#define TILE 16
#define TILE_ITERS 64

groupshared float sTile[(TILE + 4) * (TILE + 4)];
groupshared uint sChanged;

[numthreads(TILE, TILE, 1)] void FillTileCS(uint3 gid : SV_GroupID, uint3 lid : SV_GroupThreadID) {
  const int S = TILE + 2;  // Halo 1.
  const int bx = int(gid.x) * TILE, by = int(gid.y) * TILE;
  for (uint k = lid.y * TILE + lid.x; k < uint(S * S); k += TILE * TILE) {
    const int gx = int(k % uint(S)) - 1 + bx, gy = int(k / uint(S)) - 1 + by;
    sTile[k] = (gx >= 0 && gy >= 0 && gx < int(N) && gy < int(N)) ? W[gy * int(N) + gx] : 3.0e38f;
  }
  const uint x = uint(bx) + lid.x, y = uint(by) + lid.y;
  const bool valid = x < N && y < N;
  const bool active = valid && !IsEdge(x, y);
  const uint i = y * N + x;
  const float hi = valid ? H[i] : 0.0f;
  const int me = int(lid.y + 1) * S + int(lid.x + 1);
  bool any = false;
  GroupMemoryBarrierWithGroupSync();
  for (int it = 0; it < TILE_ITERS; ++it) {
    if (lid.x == 0 && lid.y == 0) sChanged = 0;
    GroupMemoryBarrierWithGroupSync();
    float target = 3.0e38f;
    if (active) {
      float low = 3.0e38f, best = 3.0e38f;
      for (int k = 0; k < 8; ++k) {
        const float wj = sTile[me + OY[k] * S + OX[k]];
        low = min(low, wj);
        best = min(best, wj + Drop * ((k & 1) ? SQRT2 : 1.0f));
      }
      target = hi > low ? hi : best;
    }
    GroupMemoryBarrierWithGroupSync();
    if (active && target < sTile[me]) {
      sTile[me] = target;
      any = true;
      InterlockedOr(sChanged, 1u);
    }
    GroupMemoryBarrierWithGroupSync();
    const uint changed = sChanged;
    GroupMemoryBarrierWithGroupSync();
    if (changed == 0) break;
  }
  if (valid) W[i] = sTile[me];
  if (any) InterlockedOr(Flag[0], 1u);
}

[numthreads(TILE, TILE, 1)] void LimitTileCS(uint3 gid : SV_GroupID, uint3 lid : SV_GroupThreadID) {
  const int S = TILE + 4;  // Halo 2 (16 neighbours reach two cells).
  const int bx = int(gid.x) * TILE, by = int(gid.y) * TILE;
  for (uint k = lid.y * TILE + lid.x; k < uint(S * S); k += TILE * TILE) {
    const int gx = int(k % uint(S)) - 2 + bx, gy = int(k / uint(S)) - 2 + by;
    sTile[k] = (gx >= 0 && gy >= 0 && gx < int(N) && gy < int(N)) ? H[gy * int(N) + gx] : 3.0e38f;
  }
  const uint x = uint(bx) + lid.x, y = uint(by) + lid.y;
  const bool valid = x < N && y < N;
  const uint i = y * N + x;
  const float cap = valid ? Critical * Strength[i] * Dx : 0.0f;
  const int me = int(lid.y + 2) * S + int(lid.x + 2);
  bool any = false;
  GroupMemoryBarrierWithGroupSync();
  for (int it = 0; it < TILE_ITERS; ++it) {
    if (lid.x == 0 && lid.y == 0) sChanged = 0;
    GroupMemoryBarrierWithGroupSync();
    float m = sTile[me];
    if (valid) {
      for (int k = 0; k < 16; ++k) m = min(m, sTile[me + KY[k] * S + KX[k]] + cap * KD[k]);
    }
    GroupMemoryBarrierWithGroupSync();
    if (valid && m < sTile[me]) {
      sTile[me] = m;
      any = true;
      InterlockedOr(sChanged, 1u);
    }
    GroupMemoryBarrierWithGroupSync();
    const uint changed = sChanged;
    GroupMemoryBarrierWithGroupSync();
    if (changed == 0) break;
  }
  if (valid) H[i] = sTile[me];
  if (any) InterlockedOr(Flag[0], 1u);
}
