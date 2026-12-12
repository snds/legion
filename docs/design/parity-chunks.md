# Prototype Parity — Chunk Plan

Bringing the TypeScript/Vite modular prototype to visual and functional parity with `legion-prototype.html`.

**Already done:** CSS theme (`styles.css`), Three.js scene, renderer, camera controller, ECS world, audio system, star catalog data.

**The gap:** HTML structure + UI wiring. The monolithic prototype's rich HUD lives entirely in HTML + vanilla JS; the modular version has a stripped-down placeholder layout.

---

## Chunk 1 · HTML Shell
Replace `index.html` body with the monolithic HUD DOM structure.

- `#dot-grid` overlay
- `#hover-tip` tooltip container
- `#dest-mode-indicator` crosshair
- `#hud` wrapper with all children:
  - `#left-dock` (Detail, Roster, Alerts icons with SVG + tooltips)
  - `#settings-dock` (gear icon)
  - `#panel-area`, `#inspector-card`, `#production-panel`
  - `#connection-canvas`
  - `#top-bar` (domain label, time compression, game clock, system status)
  - `#notif-stack`
  - `#bottom-bar` with zoom + time step tracks, pause button, separator
  - `#pause-overlay`
- Wire font imports (Share Tech, full JetBrains Mono weight range)
- Point `<script>` at existing Vite entry

**Result:** UI elements visible on screen, styled correctly, but not yet interactive.

---

## Chunk 2 · Stepped Controls
Wire up bottom-bar zoom and time controls.

- Create `src/ui/step-controls.ts`
  - `buildStepTrack()` — generates step nodes + connecting lines
  - `updateStepTrack()` — active/filled state management
  - `updateZoomBar()` — continuous proportional fill between nodes
- Align `state.ts` zoom/time constants with monolithic values:
  - `ZOOM_STEPS`: Surface(0.03), System(0.15), Heliopause(0.33), Sector(0.52), Arm(0.75), Galaxy(0.95)
  - `TIME_SPEEDS`: 1×, 60×, HR/S, DAY/S, WK/S, MO/S, YR/S
- Wire pause button toggle
- Update `input.ts` hotkeys for new speed indices

**Result:** Clickable zoom/time dot tracks with fill animation, pause overlay functional.

---

## Chunk 3 · Panel Manager
Port dock → panel interaction system.

- Create `src/ui/panel-manager.ts`
  - `open(id, renderFn, opts)` / `close()` / `toggle()` / `closeAll()`
  - Panel stack navigation (open B while A is open → A pushed to stack)
  - Dock icon active-state sync
  - Anchor modes (center, bottom for settings)
- Wire dock icon click handlers and keyboard shortcuts (I, B, N, comma)
- Panel chrome: header, subtitle, close button, tabs

**Result:** Clicking dock icons slides panels open/closed. Stack navigation works.

---

## Chunk 4 · HUD Display Updates
Dynamic text and domain theming.

- Create `src/ui/hud.ts`
  - Domain label text + class switching per zoom tier
  - Time compression display formatting (1×, 60×, HR/S, 3.6K×, etc.)
  - Game clock formatting (DAY 001 — YEAR 2347)
  - System status (bob count, fleet count)
- Subscribe to `camera:zoom-changed` and `ui:time-speed-changed` events
- Wire domain color classes on `<body>` (`.domain-surface`, `.domain-system`, etc.)

**Result:** Top bar updates live as zoom/time change. Domain label color shifts.

---

## Chunk 5 · Hover Tooltip
Object hover information display.

- Create `src/ui/tooltip.ts`
  - Position tooltip near cursor, flip when near viewport edge
  - Build HTML from entity data (planet, bob, station, system types)
  - Show on mouseover 3D objects, hide on mouseout
- Wire to raycaster in `input.ts` (mousemove → raycast → tooltip show/hide)

**Result:** Hovering over planets, bobs, and system markers shows info tooltips.

---

## Chunk 6 · Notification Overhaul
Replace current inline-styled toasts with monolithic prototype's system.

- Refactor `src/ui/notifications.ts`:
  - Toast timers with progress bars
  - Freeze/unfreeze on pause
  - Investigate button with callback
  - Dismissal animation
  - Category icons
  - Notification log (stored history with read/unread state)
- Wire badge count on dock alert icon

**Result:** Notifications appear with timer bars, pause freezes them, log accumulates.

---

## Chunk 7 · Detail & Settings Panels
Content panels for the dock.

- **Detail panel** (`src/ui/panels/detail.ts`):
  - System overview (star data, planets list, resource summary)
  - Tabbed: Overview / Planets / Resources
- **Settings panel** (`src/ui/panels/settings.ts`):
  - Font selector (11 fonts from monolithic prototype)
  - Volume sliders (master, music, SFX, ambience)
  - Theme CSS variable overrides
  - Keyboard shortcuts reference
  - Reset to defaults

**Result:** I key opens system detail. Comma key opens settings with live font/volume controls.

---

## Chunk 8 · Roster Panel
Bob management panel.

- Create `src/ui/panels/roster.ts`:
  - Bob list with color dot, name, callsign, focus archetype badge
  - Selection state (click to select, highlight)
  - Status display (health, current action, coordinates)
  - Send-to-system button (enters destination mode)
  - Sections: In-System / In-Transit / Network-Wide

**Result:** B key opens roster. Bobs listed with focus badges. Selection highlights.

---

## Chunk 9 · Selection & Inspector
Click-to-inspect system.

- Wire left-click raycasting in `input.ts`
- Create `src/ui/inspector.ts`:
  - Inspector card (left panel on entity select)
  - Entity type templates: planet info, bob detail, station detail
  - Module list, health bar, schematic ASCII art
- Create `src/ui/production.ts`:
  - Production panel (right panel on factory select)
  - Build queue with progress bars
  - Available blueprints list
- Connection canvas (line from inspector to selected object)

**Result:** Clicking a planet/bob opens inspector card. Factory selection shows production panel.

---

## Chunk 10 · Scene Visual Parity
3D content from monolithic prototype not yet in modular version.

- Strategic overlay (`G` key): ecliptic grid, distance rings, influence volumes
- Heliopause volumetric shell (verify visual match)
- Stations (orbital platforms, mining outposts)
- Comets with particle trails
- Galaxy spiral arms with sector labels (arm/galaxy zoom tiers)
- Oort cloud particle band
- Layer visibility management per zoom tier

**Result:** Full visual parity across all 6 zoom tiers.

---

## Execution Order
Chunks 1–4 form the foundational UI shell. Each subsequent chunk adds a self-contained feature. Chunks can be done in order or cherry-picked once 1–4 are complete.
