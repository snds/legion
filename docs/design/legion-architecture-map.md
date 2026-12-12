# Legion — Production Architecture Map

## Project Structure (32 source files, 6,489 lines)

```
legion-project/
├── index.html                          # UI shell with HW2-style interface
├── package.json                        # Vite + Three.js + all production deps
├── tsconfig.json                       # ES2022, strict, path aliases
├── vite.config.ts                      # Code splitting, path aliases
└── src/
    ├── main.ts                         # Boot sequence + game loop [272 LOC]
    ├── declarations.d.ts               # Module type declarations
    │
    ├── core/                           # Foundation layer — zero external deps
    │   ├── components.ts               # bitECS SoA component definitions [235]
    │   ├── world.ts                    # World instance, string table, entity factories [256]
    │   ├── systems.ts                  # ECS systems: orbital, velocity, transit, sync [166]
    │   ├── state.ts                    # Centralized game state + time/zoom config [189]
    │   ├── events.ts                   # Type-safe pub/sub event bus [144]
    │   ├── input.ts                    # Keyboard + mouse → game actions [155]
    │   └── camera.ts                   # Orbital camera controller [63]
    │
    ├── render/                         # Three.js visualization — reads from ECS
    │   ├── renderer.ts                 # WebGPU with automatic WebGL 2 fallback [109]
    │   ├── scene.ts                    # Scene graph, layers, render object map [110]
    │   ├── icons.ts                    # Canvas billboard icons, 4× supersampling [259]
    │   ├── objects.ts                  # 3D mesh factories per entity type [237]
    │   └── particles.ts               # Stars, Milky Way, debris disk [167]
    │
    ├── simulation/                     # Game logic — writes to ECS
    │   ├── pathfinding.ts              # ngraph.path star-system routing [327]
    │   ├── steering.ts                 # Yuka fleet movement + Virtual Leader [280]
    │   └── ai/
    │       ├── blackboard.ts           # 3-level shared knowledge for multi-Bob AI [327]
    │       ├── utility-scorer.ts       # Personality-driven goal scoring [353]
    │       ├── behavior-trees.ts       # mistreevous tree definitions per goal [253]
    │       └── ai-manager.ts           # Orchestration + staggered evaluation [259]
    │
    ├── audio/                          # Adaptive audio — 3 bus architecture
    │   ├── audio-manager.ts            # Master bus + mix profiles [265]
    │   ├── music.ts                    # Tone.js adaptive layers + crossfade [253]
    │   ├── sfx.ts                      # Howler.js sound effects + pooling [178]
    │   └── ambience.ts                 # Layered ambient soundscapes [197]
    │
    ├── persistence/                    # Save/load — OPFS + Dexie + fflate
    │   ├── save-manager.ts             # Orchestration, autosave, custom JSON [280]
    │   ├── save-worker.ts              # Web Worker for off-thread I/O [196]
    │   └── save-db.ts                  # Dexie IndexedDB metadata store [79]
    │
    ├── network/                        # Multiplayer-ready command architecture
    │   ├── commands.ts                 # Serializable command type definitions [134]
    │   └── command-bus.ts              # Dispatch, history, network queue [147]
    │
    ├── data/                           # Game content tables
    │   └── star-catalog.ts             # Star systems, planets, Bobs, build items [148]
    │
    ├── ui/                             # Interface systems
    │   └── notifications.ts            # Toast notification system [159]
    │
    └── debug/                          # Development tools
        └── debug-overlay.ts            # FPS, ECS, AI, graph stats (F3 toggle) [145]
```

## System Data Flow

```
Input → Commands → ECS Components → Systems → Render Objects → GPU
                 ↑                     ↓
            Command Bus           AI Manager ← Utility Scorer
                 ↑                     ↓            ↑
            Save Manager          Blackboard    Personality
                 ↓                     ↓
            OPFS Worker           Behavior Trees
                                       ↓
                                  Task Board → Steering → Position Updates
```

## Dependency Budget (< 250 KB total)

| Library         | Size   | Purpose                          |
|----------------|--------|----------------------------------|
| bitECS          | ~5 KB  | Entity Component System          |
| ngraph.path     | ~8 KB  | Star-system graph routing        |
| Yuka            | ~40 KB | Steering behaviors + formation   |
| mistreevous     | ~15 KB | Behavior tree runtime            |
| Howler.js       | ~7 KB  | Sound effects                    |
| Tone.js         | ~150 KB| Adaptive music engine            |
| Dexie.js        | ~18 KB | IndexedDB wrapper for save meta  |
| fflate          | ~8 KB  | Gzip compression for save files  |

## Build Commands

```bash
npm install          # Install all dependencies
npm run dev          # Vite dev server with hot reload
npm run build        # Production build (code-split chunks)
npm run preview      # Preview production build
```

## Vite Code Splitting

The build produces optimized chunks:
- `three` — Three.js core (largest, cached aggressively)
- `audio` — Howler.js + Tone.js (lazy-loaded after user interaction)
- `ai` — mistreevous + Yuka (loaded during game init)
- `persistence` — Dexie + fflate (loaded on first save/load)
