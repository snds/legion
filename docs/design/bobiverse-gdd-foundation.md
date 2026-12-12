# Bobiverse: Replication Protocol
## Game Design Document â€” Foundation Draft

---

## High Concept

A scale-shifting strategy game where players begin as a single self-replicating von Neumann probe, expanding across star systems through cloning, resource extraction, and technological advancement. Gameplay flows between intimate real-time management and grand strategic planning through a unified "temporal zoom" interface.

**Genre Blend**: 4X / Real-Time Strategy / Factory Builder / Space Simulation

**Reference Touchstones**: Dyson Sphere Program, Stellaris, Factorio, Homeworld, Universal Paperclips

---

## Core Design Pillars

### 1. Exploration
- Surveying star systems for resources, anomalies, and pre-spacefaring civilizations
- Discovering alien species (hostile, neutral, uplifting candidates)
- Charting viable expansion routes based on resource density and travel time

### 2. Research
- Branching tech tree expanding fabrication, propulsion, computation, and defense capabilities
- Distributed research across Bob instances accelerates discovery
- Emergent specialization as different Bobs pursue divergent research paths

### 3. Strategic Defense
- Protecting established systems from hostile aliens (Others analog)
- Managing conflicts between Bob factions with diverging philosophies
- Fortifying key systems while maintaining expansion momentum

---

## The Temporal Zoom System

The central UX innovation: a continuous scale that governs both camera perspective and time flow.

| Zoom Level | Perspective | Time Scale | Primary Activities |
|------------|-------------|------------|-------------------|
| **Intimate** | First-person / cockpit | Real-time | Direct combat, precision mining, anomaly investigation |
| **Local** | Orbital / system view | Hours per second | Factory layout, station construction, local fleet coordination |
| **Regional** | Star cluster map | Weeks per second | Multi-system logistics, colony oversight, trade routes |
| **Galactic** | Full star map | Years per second | Strategic planning, civilizational arcs, relativistic fleet deployment |

**Key Behavior**: Zooming out compresses time but abstracts control. Zooming in grants precision but costs galactic time. Players must balance attention across scales.

---

## Progression Arc

### Phase 1: Awakening (Tutorial / Early Game)
- Single Bob awakens in a new star system
- Establish first mining operations and basic fabrication
- Construct initial habitat and computation substrate
- First replication: create Bob-2

### Phase 2: Cohort Building (Early-Mid Game)
- Manage 2-8 Bobs across 1-3 star systems
- Specialize Bobs into roles (explorer, engineer, defender)
- Encounter first alien signals or species
- Begin interstellar probe launches to neighboring systems

### Phase 3: Network Expansion (Mid Game)
- 10-50+ Bobs across multiple systems
- Delegation becomes essentialâ€”assign Bobs autonomy levels
- Face first major threat (Others-type aggressor or resource scarcity)
- Diplomatic or military contact with alien civilizations
- Tech tree branches significantly based on player focus

### Phase 4: Civilizational Stewardship (Late Game)
- Hundreds of Bobs spanning dozens of systems
- Long-term projects: Dyson swarms, uplift programs, megastructures
- Galaxy-scale strategic decisions
- Victory conditions become available

---

## Core Mechanics

### Replication System
- Each Bob requires significant resources and time to clone
- New Bobs inherit base tech but develop individual "drift" (personality variance)
- Drift influences AI behavior when delegated and can create factional tension
- Players name and track individual Bobs

### Factory / Fabrication
- Modular production chains for materials, components, and spacecraft
- Efficiency optimization through layout and logistics
- Scale from personal 3D printers to system-spanning industrial networks

### Fleet & Combat
- Design and construct drones, fighters, and capital ships
- Real-time tactical combat when zoomed in
- Automated fleet behavior patterns when zoomed out
- Bob survivability is paramountâ€”losing a Bob is significant

### Diplomacy & Uplift
- Interact with alien species through communication research
- Choose engagement philosophy: uplift, observe, trade, avoid, or conflict
- Pre-spacefaring civilizations can be guided across centuries (at galactic zoom)

### Delegation & Autonomy
- Assign Bobs behavioral priorities and autonomy levels
- Higher autonomy = less micromanagement but potential drift from player intent
- Create standing orders, contingencies, and response protocols

---

## Resource Categories

| Category | Examples | Primary Use |
|----------|----------|-------------|
| **Raw Materials** | Iron, silicon, water ice, rare earths | Fabrication input |
| **Energy** | Solar collection, fusion fuel, antimatter | All operations |
| **Computation** | Processing substrate, quantum cores | Research, simulation, Bob consciousness |
| **Exotic** | Alien artifacts, anomalous matter | Advanced tech, unique capabilities |

---

## Threat Taxonomy

| Threat Type | Characteristics | Response Options |
|-------------|-----------------|------------------|
| **The Others** (analog) | Aggressive, expansionist alien AI | Military defense, preemptive strikes, stealth |
| **Hostile Organics** | Territorial alien civilizations | Diplomacy, deterrence, avoidance |
| **Rogue Bobs** | Divergent clones with conflicting goals | Negotiation, isolation, conflict |
| **Environmental** | Stellar events, asteroid impacts, radiation | Engineering solutions, evacuation |

---

## Victory Conditions (Preliminary)

- **Expansion Victory**: Establish presence in X star systems
- **Technological Victory**: Complete ultimate tech tree branch (e.g., intergalactic travel)
- **Stewardship Victory**: Successfully uplift Y civilizations to spacefaring status
- **Survival Victory**: Eliminate or neutralize all existential threats
- **Sandbox Mode**: Disable victory conditions for open-ended play

---

## Open Design Questions

1. **Multiplayer**: Cooperative Bob network? Competitive separate origins?
2. **Narrative**: Procedural events only, or scripted story beats referencing source material?
3. **Bob Mortality**: Permadeath with save restrictions, or recoverable backups?
4. **Map Generation**: Fully procedural, semi-curated, or hand-crafted galaxy?

---

## Next Document Sections (On Request)

- Detailed Tech Tree Structure
- UI/UX Wireframes for Temporal Zoom
- Audio & Visual Style Guide
- Economy Balancing Framework
- Tutorial Flow Design
