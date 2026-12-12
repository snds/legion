# Visual Issues — Resolution Status
## All 7 Issues Resolved

---

### Issue 1: Galaxy Rewrite ✅ RESOLVED
**File**: `src/render/galaxy.ts` (new, 559 lines)

Replaced the 25K-particle, 49-WU-radius galaxy with:
- **Scale**: KPC = 333 world units per kiloparsec → 15 kpc radius ≈ 5000 WU
- **80K spiral arm particles** across 4 arms with twist + spread
- **15K bulge particles** with concentrated center distribution
- **5K halo particles** in a spherical distribution above/below disk
- **35 nebula clusters** (magenta/blue-purple additive-blended sprites along arms)
- **Bright core glow** (two layered additive sprites: 2000 WU + 4000 WU)
- Galaxy fills the viewport at ARM/GALAXY camera ranges

---

### Issue 2: Galactic Coordinate Offset ✅ RESOLVED
**File**: `src/render/galaxy.ts` — `getGalaxyOffset()`

Galaxy built in galactic coordinates (Sgr A* at origin, Sol at 8.3 kpc from center). `getGalaxyOffset()` computes the vector to shift the galaxy group so ε Eridani's galactic position aligns with scene origin (0,0,0). Applied in `main.ts` via `galaxyGroup.position.copy(getGalaxyOffset())`.

Result: zooming out from system view transitions seamlessly into the galaxy with the local star cluster correctly positioned in the Orion-Cygnus arm.

---

### Issue 3: Icon System ✅ ALREADY IMPLEMENTED
**Files**: `icons.ts` (260 lines), `icon-system.ts` (164 lines), `objects.ts` (251 lines), `visibility.ts` (205 lines)

Full Homeworld-style icon pipeline was already in place:
- `icons.ts` — Canvas-rendered billboard factory with 6 shapes (diamond, circle, triangle, square, hex, star), glow, labels, sublabels, texture caching
- `icon-system.ts` — LOD manager: `scaleFixed()` (constant screen-pixel size via FOV math), `meshFading()`, `meshFull_iconOn()`, `iconOnly()`
- `objects.ts` — Every entity factory (star, planet, bob) creates and attaches icon sprites with `userData.isIcon = true`
- `visibility.ts` — `updateIconStates()` runs per frame, applies correct mesh/icon crossfade per zoom domain

---

### Issue 4: Galaxy-Scale Content ✅ RESOLVED
**File**: `src/render/galaxy.ts`

All strategic map content ported from monolithic:
- **Sgr A* marker** — sphere + glow sprite + "SGR A*" + "MILKY WAY" labels
- **Sector grid** — concentric rings every 5 kpc + 4 quadrant dividers
- **Quadrant labels** — ALPHA, BETA, GAMMA, DELTA positioned at 10 kpc
- **Arm labels** — ORION-CYGNUS, PERSEUS, SAGITTARIUS
- **12 known star systems** as galactic markers with labels, glows, influence spheres
- **Bob Space overlay** — connecting lines between all bob-active systems
- **3 alien civilizations** — Others, Deltans, Pav with influence spheres + boundary rings + labels
- **Transit lines** — Magellan in transit to TRAPPIST-1 with progress marker + glow
- **Sol "You Are Here"** — ring marker at Sol's galactic position

---

### Issue 5: Camera Curve Alignment ✅ RESOLVED BY SCALE FIX

Camera distance curve unchanged:
- ARM: 3199–7159 WU
- GALAXY: 7159–12559 WU

Galaxy with KPC=333: radius ≈ 5000 WU, diameter ≈ 10000 WU. At ARM zoom (3199 WU), galaxy fills most of the viewport. At GALAXY zoom (12559 WU), full galaxy visible with surrounding space. Far plane (200000) accommodates all distances.

---

### Issue 6: Background Star Fade ✅ ALREADY IMPLEMENTED
**File**: `src/render/visibility.ts` — `setBackgroundOpacity()`

Background stars (`name: 'background-stars'`) already fade per zoom tier:
- Surface/System/Heliopause: opacity 0.85
- Sector: opacity 0.6
- ARM: opacity 0.15 (galaxy particles dominate)
- Galaxy: opacity 0.08 (near-invisible)

---

### Issue 7: Time Format ✅ ALREADY CORRECT
**File**: `src/ui/hud.ts` — `fmtTC()` + `fmtNum()`

`fmtNum()` already returns integer format for whole numbers: `n % 1 < 0.05 ? Math.round(n).toString() : n.toFixed(1)`. DAY/S at tc=86400 → `fmtNum(1)` → `"1"` → `"1 DAY/S"`.

---

## Files Modified/Created

| File | Action | Lines |
|------|--------|-------|
| `src/render/galaxy.ts` | **NEW** | 559 |
| `src/render/scene-objects.ts` | Removed old galaxy code | 269 (was 350) |
| `src/main.ts` | Updated imports, galaxy wiring | ~4 lines changed |
