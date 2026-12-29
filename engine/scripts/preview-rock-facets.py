# Offline preview of the Unreal spike's fractured-rock shader (rockmat, FracturedRock custom
# node in PlanetLitTerrainSpike.cpp): a NumPy port shaded on two 30 m faces, so patterns can be
# judged before a Mac run. Usage: python3 preview-rock-facets.py [out.png]
import numpy as np, sys
from PIL import Image

def hash3(idv, salt, mul, add):
    v = ((idv.astype(np.int64) + salt) & 0xffffffff).astype(np.uint64)
    v = (v * mul + add) & 0xffffffff
    x, y, z = v[..., 0].copy(), v[..., 1].copy(), v[..., 2].copy()
    M = 0xffffffff
    x = (x + y * z) & M; y = (y + z * x) & M; z = (z + x * y) & M
    x ^= x >> 16; y ^= y >> 16; z ^= z >> 16
    x = (x + y * z) & M; y = (y + z * x) & M; z = (z + x * y) & M
    return np.stack([x, y, z], -1).astype(np.float64) / 4294967295.0
def vnoise(P, wl, seed):
    q = P / wl; iq = np.floor(q); f = q - iq; u = f * f * (3 - 2 * f)
    acc = 0
    for k in range(8):
        c = np.array([k & 1, (k >> 1) & 1, k >> 2])
        h = hash3(iq.astype(np.int64) + c, seed, 1664525, 1013904223)[..., 0] * 2 - 1
        w = np.prod(np.where(c == 1, u, 1 - u), -1)
        acc = acc + w * h
    return acc
def facets(P, stretch=1.8):
    G = np.zeros_like(P); tone = np.zeros(P.shape[:-1]); edge_all = np.ones(P.shape[:-1])
    for o, (S, A) in enumerate([(9.0, 1.0), (3.0, 0.5), (1.0, 0.25)]):
        q = P / S + 0.4 * np.stack([vnoise(P, S * 1.5, 90 + o), vnoise(P, S * 1.5, 93 + o), vnoise(P, S * 1.5, 96 + o)], -1)
        q[..., 2] *= stretch
        iq = np.floor(q); fq = q - iq
        f1 = np.full(P.shape[:-1], 1e9); f2 = f1.copy(); best = np.zeros(P.shape, np.int64)
        for k in range(27):
            c = np.array([k % 3, (k // 3) % 3, k // 9]) - 1
            idv = iq.astype(np.int64) + c
            h = hash3(idv, 1048576 + o * 7919, 1664525, 1013904223)
            d = c + h - fq; dd = (d * d).sum(-1)
            m1 = dd < f1; m2 = (~m1) & (dd < f2)
            f2 = np.where(m1, f1, np.where(m2, dd, f2)); best = np.where(m1[..., None], idv, best); f1 = np.where(m1, dd, f1)
        r = hash3(best, 2097152 + o * 104729, 22695477, 1) * 2 - 1
        G += A * 0.9 * r; tone += A * 0.25 * r[..., 0]
    # roughness: finite-difference gradient of fbm
    e = 0.05
    def fbm(X):
        return sum(0.5 ** i * vnoise(X, 1.2 * 0.5 ** i, 200 + i) for i in range(3))
    f0 = fbm(P)
    Gr = np.stack([(fbm(P + np.array([e, 0, 0])) - f0), (fbm(P + np.array([0, e, 0])) - f0), (fbm(P + np.array([0, 0, e])) - f0)], -1) / e
    G += 0.12 * Gr
    return G, np.clip(0.75 + tone + 0.15 * f0, 0, 1)
outs = []
for ang, az in [(60, 0), (40, 30)]:
    n = 400; u, v = np.meshgrid(np.linspace(0, 30, n), np.linspace(0, 30, n))
    a = np.radians(ang); b = np.radians(az)
    P = np.stack([u * np.cos(b) + 5000.3, u * np.sin(b) + v * np.cos(a) + 3000.7, v * np.sin(a) + 1500.0], -1)
    N = np.cross(np.array([np.cos(b), np.sin(b), 0]), np.array([0, np.cos(a), np.sin(a)])); N /= np.linalg.norm(N)
    if N[2] < 0: N = -N
    G, alb = facets(P)
    T = G - (G @ N)[..., None] * N
    Nn = N - T; Nn /= np.linalg.norm(Nn, axis=-1, keepdims=True)
    L = np.array([0.4, -0.7, 0.55]); L /= np.linalg.norm(L)
    shade = np.clip(Nn @ L, 0, 1) * 0.85 + 0.12
    outs.append((np.clip(shade * alb * 0.55, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)[::-1])
W = np.full((400, 810), 255, np.uint8); W[:, :400] = outs[0]; W[:, 410:] = outs[1]
Image.fromarray(W).save(sys.argv[1] if len(sys.argv) > 1 else 'rock-facets-preview.png')
