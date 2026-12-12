# Legion Project Audit
**Bobiverse: Replication Protocol** | March 27, 2026

---

## Executive Summary

The Legion project has a remarkably thorough design foundation: 19 source documents totaling ~250K+ characters, a production-ready TypeScript architecture (32 files, ~6,500 LOC), 8 custom Claude skills, and a working prototype with 158K-particle galaxy rendering. The GDD coverage is unusually comprehensive for a pre-production project.

That said, the audit surfaces three categories of findings: structural gaps where systems don't yet connect to each other, contradictions between documents, and underdeveloped areas that will create implementation risk if left unresolved. None are fatal, but several are blocking for vertical slice.

---

## Document Inventory

| Document | Focus | Size | Maturity |
|---|---|---|---|
| Foundation Draft | High concept, pillars, progression | 6.5 KB | Superseded by Master |
| Master GDD | Unified reference (13 sections) | 39 KB | Authoritative |
| Temporal Zoom UX | Core innovation: zoom-time coupling | 15 KB | Production-ready |
| Delegation, AI & Tech | Bob autonomy, behavior trees, tech tree | 16 KB | Strong concept, light on math |
| Factory & Production | Construction domains, production chains | 20 KB | Production-ready |
| Combat & Victory | Fleet composition, victory conditions | 19 KB | Solid systems design |
| Threats & Diplomacy | Contact stages, species, reputation | 20 KB | Well-structured |
| Narrative Design | Persona creation, events, lore delivery | 25 KB | Strong framework |
| Onboarding & Tutorial | 8-chapter diegetic tutorial | 26 KB | Very thorough |
| Audio Direction | Activity-driven music system | 9 KB | Clear composition philosophy |
| Audio-Visual Direction | Full aesthetic thesis + audio synthesis | 34 KB | Most comprehensive doc |
| Visual Tiers | 4-tier tech evolution visual language | 16 KB | Excellent art direction |
| Open Questions Summary | 40+ prioritized design decisions | 23 KB | Well-organized backlog |
| Architecture Map | Codebase structure + dependency budget | 6 KB | Current |

**Supporting artifacts**: `index.html` (UI shell), `legion-prototype.html` (working 158K-line prototype), `package.json`, `tsconfig.json`, `vite.config.md`

---

## What's Working Well

**Temporal Zoom as core innovation.** The zoom-time coupling system is the strongest design element — well-specified across UX, interaction model, visual abstraction (Supreme Commander-style iconography), and audio integration. It touches every other system coherently.

**Documentation-first methodology.** The breadth of pre-production documentation is unusual and valuable. Design intent is clearly stated for each system, which makes implementation decisions traceable.

**Architecture discipline.** The codebase follows clean separation: core (zero external deps) → render (reads ECS) → simulation (writes ECS) → audio/persistence/network as supporting layers. Dependency budget under 250 KB is well-considered for a browser target. The command pattern architecture already anticipates multiplayer.

**Visual identity.** The "NASA-industrial meets Homeworld" aesthetic thesis is specific enough to guide art direction without being prescriptive. The 4-tier visual progression (Pioneer → Transcendent) gives a clear art production roadmap. Audio direction is equally strong — the activity-parameter music system is well-conceived.

**Scope management.** Strategic deferrals (Stewardship/Uplift to expansion, multiplayer to post-launch) demonstrate mature scoping. The open questions doc with BLOCKING/SHIP/POST-LAUNCH prioritization is a strong project management artifact.

---

## Critical Findings

### 1. Personality System Fragmentation (High Priority)

Two separate personality models exist across documents without reconciliation:

**Narrative doc** defines persona creation with axes: Optimism/Pragmatism, Humor/Gravity, Independence/Connection, plus quirks and naming conventions.

**Delegation/AI doc** defines personality drift with vectors: Caution, Sociability, Curiosity, Efficiency, Attachment.

These are clearly related but never explicitly mapped to each other. Questions that need answering: Are the narrative axes the player-facing labels for the drift vectors? Do they share a data model? When a "Surviving a close call → Caution increases" event fires, does it also affect the Optimism/Pragmatism axis? How does the persona creation screen seed the drift vectors?

**Risk**: Two engineers implementing these separately will create divergent systems that don't compose.

**Recommendation**: Create a unified personality schema document that maps narrative axes to drift vectors, defines the shared data model, and specifies which system owns what.

---

### 2. Economic Model Absent (High Priority)

Factory & Production is spatially detailed but economically empty. Missing elements: resource demand curves and growth rates, trade balancing between Bobs and alien species, inflation/deflation mechanics, resource sinks that prevent late-game stagnation, and what "control 40% of galactic resource production" (Economic Victory) actually means mechanically.

The production chains are well-specified (Raw → Refined → Components → Assemblies → Products), but there's no economic simulation layer that governs pricing, scarcity, or demand.

**Risk**: Without this, playtesting will reveal either trivial economies (everything is abundant) or frustrating bottlenecks (arbitrary scarcity) with no levers to tune.

**Recommendation**: Design an economy balancing framework before vertical slice. Define baseline resource generation rates, consumption ratios, and at least one scarcity mechanic.

---

### 3. Ship Construction Pipeline Gap (Medium Priority)

Combat describes a detailed ship design system (hull frameworks, hardpoints, module slots), and Factory/Production describes production buildings (including "Shipyard" and "Assembly Plant"), but the connection between them is never specified. What resources does a Destroyer consume? How long does construction take? Is ship design a player action or tech-unlocked? How does the blueprint system interact with ship templates?

**Recommendation**: Add a "Ship Production" subsection bridging Combat and Factory docs.

---

### 4. Late-Game Engagement Undefined (Medium Priority)

Documents acknowledge late-game challenges (hundreds of Bobs, dozens of systems) but don't solve them. The delegation system is designed to reduce micromanagement, but "player receives summaries only" at Autonomy Level 4 risks becoming a screensaver. Megastructures take "decades" of game time — what is the player doing during that time? Anti-stalemate mechanics in Combat feel reactive, not engaging.

**Risk**: The game's most ambitious systems (scale, delegation, temporal zoom) converge in late game where engagement design is thinnest.

**Recommendation**: Define 2-3 "late game loops" — recurring activities that remain engaging at Galactic scale. Consider crisis events, inter-Bob factional arcs, or emergent diplomatic crises as late-game content drivers.

---

### 5. Blocking Decisions Still Open (High Priority)

The Open Questions doc identifies 12 BLOCKING decisions. Several directly affect architecture:

- **Multiplayer architecture** (cooperative vs. competitive) — affects command bus design, which is already implemented
- **Bob mortality model** (permadeath vs. backups) — affects save system design
- **Map generation** (procedural vs. curated) — affects data model for star-catalog.ts
- **Narrative structure** (procedural vs. scripted) — affects event system complexity

The codebase has made implicit decisions (command pattern suggests multiplayer-ready, OPFS persistence suggests client-side saves) but these aren't documented as resolved decisions.

**Recommendation**: Resolve the top 4 blocking questions and document decisions in the Master GDD. Several already have strong framework recommendations in the Open Questions doc that just need formal acceptance.

---

## Contradictions & Inconsistencies

**Research diminishing returns**: Delegation doc says "Diminishing returns beyond 3-4 Bobs on identical research." Tech Tree section says "Distributed Research" with "multiple Bobs researching the same technology pool points." It's unclear whether the 3-4 Bob limit is per-technology, per-branch, or total.

**Bob replication cost**: Delegation doc treats replication as a narrative/progression milestone. Factory doc lists "Replication Bay + Massive Computation" as a facility. Combat doc mentions "consciousness preservation" and "backup storage." No document specifies the actual resource cost for creating a new Bob, which is arguably the most important number in the game.

**Foundation Draft vs. Master GDD**: The Foundation Draft is still in the knowledge base but is fully superseded by the Master GDD. It includes reference touchstones (Universal Paperclips, Dyson Sphere Program) that the Master GDD drops, and uses slightly different pillar descriptions. Having both creates ambiguity about which is canonical.

**Visual Tiers vs. Audio-Visual Direction**: Both documents describe visual progression, with some overlap in material descriptions and reference imagery. The Visual Tiers doc is more granular; the Audio-Visual doc is more atmospheric. Neither cross-references the other.

---

## Coverage Gaps

**Performance architecture**: Managing potentially thousands of entities (Bobs, fleets, structures, alien species) across dozens of star systems in a browser. The architecture map shows bitECS and Web Workers, but no document discusses LOD strategies for simulation, entity culling at different zoom levels, or performance budgets.

**Save/load complexity**: The persistence layer exists (OPFS + Dexie + fflate) but no document addresses save file versioning, migration between game versions, or the challenge of serializing a large game state. For a game that can span "decades" of in-game time, save reliability is critical.

**Accessibility**: Onboarding covers tutorial accessibility well, but broader accessibility design (colorblind modes, screen reader support, remappable controls, subtitle customization) is scattered across documents without a unified accessibility spec.

**Mod support**: Mentioned in narrative open questions only. Given the modular architecture, documenting mod extension points early would be relatively cheap and would avoid painting the architecture into a corner.

---

## Skill Infrastructure Assessment

8 Legion-specific skills are installed and verified:

| Skill | Coverage |
|---|---|
| legion-project | Foundation context, design pillars, project state |
| lead-game-developer | Architecture, Three.js/TypeScript, ECS patterns |
| lead-art-director | Visual strategy, shader/material authoring |
| threejs-materials-master | PBR material code generation |
| threejs-vfx-atmosphere | Post-processing, particles, atmospheric effects |
| lead-game-designer | (referenced but not in current skill list — may have been renamed or removed) |
| glsl-shader-architect | (referenced in session but not in current available skills) |
| webgpu-advanced-rendering | (referenced in session but not in current available skills) |

**Note**: The session transcript from "Create game design and development skillsets" lists 8 skills, but only 5 appear in the current available skills list. Three skills (lead-game-designer, glsl-shader-architect, webgpu-advanced-rendering) may have been renamed, removed, or are on a different machine. Worth verifying.

The workspace-bootstrap skill was updated to include Legion trigger words, which means saying "legion" in a new conversation should automatically load project context.

---

## Prototype State

The `legion-prototype.html` (185 KB) is a monolithic HTML file containing a working Three.js prototype. The `index.html` UI shell implements a Homeworld 2-style interface with time controls, zoom bar, and resource display. The production architecture (32 TypeScript files) represents a well-organized refactoring of the prototype into modular concerns.

Last active development session (per memory.md) focused on visual improvements: 158K-particle galaxy system, nebula sprites, core glow effects, Homeworld-style tactical icons with zoom-based crossfading.

---

## Recommended Next Steps

**Immediate (before vertical slice)**:
1. Resolve the 4 most impactful BLOCKING decisions: multiplayer architecture, Bob mortality, map generation, narrative structure
2. Unify the personality system across Narrative and Delegation/AI docs
3. Define Bob replication cost — this single number governs the entire progression curve

**Short-term**:
4. Draft an economy balancing framework connecting Factory/Production to victory conditions
5. Bridge the ship construction pipeline between Combat and Factory docs
6. Verify skill integrity across machines (3 skills may be missing)

**Before production**:
7. Write a performance budget document (entity counts, frame time targets, LOD strategy)
8. Design 2-3 late-game engagement loops
9. Create a unified accessibility spec
10. Remove or archive the Foundation Draft to eliminate ambiguity with Master GDD

---

*Generated from audit of 14 design documents, 1 architecture map, 2 prototype files, project memory, and 2 session transcripts.*
