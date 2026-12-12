# Bobiverse: Replication Protocol
## Master Game Design Document

**Version**: 1.0 â€” Foundation  
**Status**: Pre-Production  
**Scope**: Core Systems (Stewardship/Uplift deferred to expansion)

---

# Table of Contents

1. [High Concept & Design Pillars](#1-high-concept--design-pillars)
2. [The Temporal Zoom System](#2-the-temporal-zoom-system)
3. [Progression Arc](#3-progression-arc)
4. [Delegation & Autonomy](#4-delegation--autonomy)
5. [AI Behavior System](#5-ai-behavior-system)
6. [Technology Tree](#6-technology-tree)
7. [Alien Contact & Diplomacy](#7-alien-contact--diplomacy)
8. [Threat Systems](#8-threat-systems)
9. [Factory & Production](#9-factory--production)
10. [Combat Systems](#10-combat-systems)
11. [Victory & Defeat Conditions](#11-victory--defeat-conditions)
12. [Open Design Questions](#12-open-design-questions)
13. [Future Expansion: Stewardship & Uplift](#13-future-expansion-stewardship--uplift)

---

# 1. High Concept & Design Pillars

## High Concept

A scale-shifting strategy game where players begin as a single self-replicating von Neumann probe, expanding across star systems through cloning, resource extraction, and technological advancement. Gameplay flows between intimate real-time management and grand strategic planning through a unified "temporal zoom" interface.

**Genre Blend**: 4X / Real-Time Strategy / Factory Builder / Space Simulation

**Reference Touchstones**: Dyson Sphere Program, Stellaris, Factorio, Satisfactory, Homeworld, Supreme Commander, Anno, Sins of a Solar Empire, Civilization

**Source Material**: Bobiverse book series by Dennis E. Taylor

---

## Core Design Pillars

### Exploration
- Surveying star systems for resources, anomalies, and alien civilizations
- Discovering species (hostile, neutral, potential trade partners)
- Charting viable expansion routes based on resource density and travel time

### Research
- Branching tech tree expanding fabrication, propulsion, computation, and defense capabilities
- Distributed research across Bob instances accelerates discovery
- Emergent specialization as different Bobs pursue divergent research paths

### Strategic Defense
- Protecting established systems from hostile aliens (Others analog)
- Managing conflicts between Bob factions with diverging philosophies
- Fortifying key systems while maintaining expansion momentum

---

## Resource Categories

| Category | Examples | Primary Use |
|----------|----------|-------------|
| **Raw Materials** | Iron, silicon, water ice, rare earths | Fabrication input |
| **Energy** | Solar collection, fusion fuel, antimatter | All operations |
| **Computation** | Processing substrate, quantum cores | Research, simulation, Bob consciousness |
| **Exotic** | Alien artifacts, anomalous matter | Advanced tech, unique capabilities |

---

# 2. The Temporal Zoom System

## Design Intent

The central UX innovation: a continuous scale that governs both camera perspective and time flow. Close engagement means real-time precision; distant oversight means relativistic planning.

**Core Principle**: Zoom level directly governs time compression. Players who want real-time precision must accept the cognitive cost of lost galactic time.

---

## The Four Zoom Domains

### Domain 1: Intimate Scale

| Attribute | Value |
|-----------|-------|
| **Perspective** | First-person cockpit / third-person avatar |
| **Time Flow** | Real-time (1:1) |
| **Camera** | Free look, orbit around Bob or controlled unit |

**Primary Activities:**
- Direct combat engagement
- Anomaly investigation requiring physical presence
- Precision construction or repair tasks
- First contact scenarios

**Interaction Model:**
- Direct movement controls (WASD or controller)
- Targeting reticle for weapons/tools
- Interaction prompts for objects and interfaces
- HUD elements: health/shields, ammunition, local sensors

---

### Domain 2: Local Scale

| Attribute | Value |
|-----------|-------|
| **Perspective** | Orbital / system view |
| **Time Flow** | Accelerated (1 second = minutes to hours, adjustable) |
| **Camera** | Free orbit around system center |

**Primary Activities:**
- Factory layout and construction
- Station and habitat design
- Local fleet coordination
- Resource extraction management

**UI Elements:**
- Production sidebar (Factorio-style)
- Local resource tallies
- Construction queue
- Fleet roster panel
- Alert notifications from this system

---

### Domain 3: Regional Scale

| Attribute | Value |
|-----------|-------|
| **Perspective** | Star cluster / local space map |
| **Time Flow** | Compressed (1 second = days to weeks) |
| **Camera** | Pan across cluster |

**Primary Activities:**
- Multi-system logistics coordination
- Colony oversight across nearby systems
- Trade route establishment
- Regional threat assessment

**System Node Display:**
- Bob count and primary focus color
- Resource production summary (icons)
- Alert indicator (green/yellow/red)
- Transit traffic (incoming/outgoing)

---

### Domain 4: Galactic Scale

| Attribute | Value |
|-----------|-------|
| **Perspective** | Full star map |
| **Time Flow** | Highly compressed (1 second = months to years) |
| **Camera** | Pan across galaxy |

**Primary Activities:**
- Long-term strategic planning
- Civilizational arc decisions
- Relativistic fleet deployment
- Victory condition tracking

**Information Abstraction:**
- Systems show Bob count as number, not individuals
- Fleet strength as aggregate values
- Production as net flow rates
- Research as branch progress bars

---

## Time-Zoom Coupling

```
Zoom Level          Time Compression
    â”‚                      â”‚
    â–¼                      â–¼
Intimate â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â–º Real-time
    â”‚                      â”‚
Local â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â–º Minutes/Hours per second
    â”‚                      â”‚
Regional â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â–º Days/Weeks per second
    â”‚                      â”‚
Galactic â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â–º Months/Years per second
```

### Player Override

Within each domain, players can adjust time speed using a slider:
- **Minimum**: Near real-time (for careful observation)
- **Default**: Domain-appropriate compression
- **Maximum**: 10x domain default

### Auto-Pause Triggers (Configurable)

- Combat initiated (any scale)
- Bob destroyed or critically damaged
- New species contact
- Research completed
- Fleet arrival at destination
- Threat level change

---

## Seamless Transition Design

### Strategic Iconography (Supreme Commander-inspired)

| Object Type | Local View | Regional View | Galactic View |
|-------------|------------|---------------|---------------|
| Bob | Detailed ship model | Ship silhouette + name | Count number |
| Fleet | Individual ships | Formation icon + strength | Aggregate arrow |
| Station | 3D structure | Simplified icon + type | Dot on system |
| System | N/A (inside it) | Star + status ring | Density point |

### Context Preservation

When zooming out and back in:
- Last selected object remains selected
- Camera returns to same relative position
- UI panel states preserved
- Active orders continue

---

## Control Schemes

### Mouse + Keyboard

| Input | Function |
|-------|----------|
| Scroll wheel | Zoom in/out (continuous) |
| Middle mouse drag | Pan camera |
| Right mouse drag | Orbit camera (Local/Intimate) |
| Left click | Select |
| Spacebar | Pause toggle |
| Tab | Cycle through owned Bobs |
| Hotkeys 1-4 | Jump to zoom domain |

### Controller

| Input | Function |
|-------|----------|
| Right stick | Camera control |
| Left stick | Pan (high zoom) / Movement (Intimate) |
| Triggers | Zoom in/out |
| Bumpers | Cycle selection |
| Start | Pause |

---

# 3. Progression Arc

## Phase 1: Awakening (Tutorial / Early Game)

- Single Bob awakens in a new star system
- Establish first mining operations and basic fabrication
- Construct initial habitat and computation substrate
- First replication: create Bob-2

## Phase 2: Cohort Building (Early-Mid Game)

- Manage 2-8 Bobs across 1-3 star systems
- Specialize Bobs into roles (explorer, engineer, defender)
- Encounter first alien signals or species
- Begin interstellar probe launches to neighboring systems

## Phase 3: Network Expansion (Mid Game)

- 10-50+ Bobs across multiple systems
- Delegation becomes essentialâ€”assign Bobs autonomy levels
- Face first major threat (Others-type aggressor or resource scarcity)
- Diplomatic or military contact with alien civilizations
- Tech tree branches significantly based on player focus

## Phase 4: Civilizational Scale (Late Game)

- Hundreds of Bobs spanning dozens of systems
- Long-term projects: Dyson swarms, megastructures
- Galaxy-scale strategic decisions
- Victory conditions become achievable

---

# 4. Delegation & Autonomy

## Design Intent

As the Bob network grows, direct control of every instance becomes impossible. The delegation system transforms this constraint into meaningful gameplay: players shape *how* their Bobs behave rather than *what* they do moment-to-moment.

---

## System Focus Assignment

When a Bob is delegated, the player assigns a **System Focus**â€”the primary mission profile that governs autonomous behavior.

| Focus Type | Description | Behavioral Priority |
|------------|-------------|---------------------|
| **Research** | Skunkworks operation, tech advancement | Build labs, run simulations, pursue assigned research branches |
| **Exploration** | Survey, probe launches, anomaly investigation | Maximize system coverage, launch interstellar scouts, catalog discoveries |
| **Industrial** | Resource extraction, manufacturing | Optimize production chains, stockpile materials, fulfill network requests |
| **Sentinel** | Defense, early warning, military readiness | Patrol, fortify, maintain fleet strength, monitor threat vectors |
| **Diplomatic** | Alien contact, negotiation, trade | Establish communication, manage relations, broker agreements |

---

## Autonomy Levels

| Level | Name | Behavior |
|-------|------|----------|
| **1** | Directive | Executes only explicit orders; queues decisions for player approval |
| **2** | Guided | Follows focus within tight parameters; flags exceptions |
| **3** | Independent | Pursues focus goals freely; reports significant events |
| **4** | Autonomous | Full self-direction; player receives summaries only |

**Tradeoff**: Higher autonomy reduces cognitive load but increases drift potential and surprise outcomes.

---

## Standing Orders

Players configure persistent conditional instructions:

| Category | Examples |
|----------|----------|
| **Resource Thresholds** | "Maintain 10,000 units of processed metals before exporting" |
| **Threat Response** | "If hostiles detected, escalate to Sentinel posture and alert network" |
| **Expansion Triggers** | "When system fully surveyed, begin replication sequence" |
| **Communication Protocols** | "Share all research findings with [Bob Group] weekly" |

---

## Delegation Interface

### Assignment Panel
- Select Bob â†’ Choose System Focus â†’ Set Autonomy Level
- Configure Standing Orders from template library or custom creation
- Set reporting frequency (real-time alerts, daily digest, weekly summary, milestone only)

### Network Overview
- Visual map showing all Bobs color-coded by focus type
- Filter by autonomy level, activity status, alert state
- Bulk assignment tools for managing large networks

---

# 5. AI Behavior System

## Design Intent

Delegated Bobs exhibit believable, productive behavior that reflects their focus assignment while developing recognizable patterns over time. The AI creates emergent stories through consistent autonomous action.

---

## Personality Drift

Over time, Bobs develop **Drift**â€”subtle variations in how they execute their focus based on accumulated experience.

### Drift Vectors

| Vector | Low End | High End |
|--------|---------|----------|
| **Caution** | Risk-tolerant, aggressive timelines | Conservative, redundant systems |
| **Sociability** | Prefers isolation, minimal comms | Frequent network contact, collaborative |
| **Curiosity** | Stays on task, ignores tangents | Pursues anomalies, broad interests |
| **Efficiency** | Quality-focused, thorough | Speed-focused, good-enough solutions |
| **Attachment** | Detached, utilitarian | Sentimental, protective of projects |

### Drift Development

- **Initial State**: New Bobs inherit baseline from their "parent" Bob with minor randomization
- **Experience Influence**: Significant events nudge drift vectors
  - Surviving a close call â†’ Caution increases
  - Successful first contact â†’ Sociability increases
  - Discovery of anomaly â†’ Curiosity increases

---

## Focus-Specific Behavior Patterns

### Research Bob (Bill Archetype)
- Builds dedicated laboratory infrastructure early
- Pursues depth over breadth in assigned tech branches
- May become protective of "their" research domain
- Shares findings selectively based on sociability drift

### Exploration Bob
- Prioritizes probe construction and launch cadence
- Maintains comprehensive system catalogs
- Drawn to anomalies and unknowns
- May range far from established network

### Industrial Bob
- Optimizes production ratios continuously
- Builds redundant extraction operations
- Responds to network resource requests efficiently
- Proposes infrastructure megaprojects

### Sentinel Bob
- Maintains fleet readiness above minimum requirements
- Conducts regular patrol patterns
- Monitors all sensor data for threat indicators
- Coordinates defense networks across systems

### Diplomatic Bob
- Prioritizes communication infrastructure
- Builds translation and analysis capabilities
- Manages ongoing relationships with alien species
- May develop sympathies that conflict with network consensus

---

## Network Dynamics

### Inter-Bob Communication
- Bobs share discoveries, requests, and alerts through the network
- Communication delay reflects relativistic distances
- High-sociability Bobs communicate more frequently

### Factional Tension
- Bobs with divergent drift profiles may disagree on priorities
- High-autonomy Bobs may act against network consensus
- Player can mediate disputes or let them resolve organically

---

# 6. Technology Tree

## Tree Structure

### Primary Branches

| Branch | Domain | Enables |
|--------|--------|---------|
| **Propulsion** | Movement, travel time, fuel efficiency | Faster expansion, fleet mobility |
| **Fabrication** | Manufacturing, construction, resource processing | Production capacity, megastructures |
| **Computation** | Processing power, simulation, AI | Research speed, Bob cognition, automation |
| **Energy** | Power generation, storage, transmission | All operations scale, exotic capabilities |
| **Materials** | Alloys, composites, exotic matter | Durability, efficiency, advanced construction |
| **Sensors** | Detection, analysis, communication | Exploration range, threat warning, diplomacy |
| **Weapons** | Offensive systems, defensive countermeasures | Combat effectiveness, deterrence |
| **Biology** | Organic systems, alien interaction | Diplomacy, alien analysis |

### Depth Tiers

| Tier | Name | Typical Unlock Timing |
|------|------|----------------------|
| **I** | Foundation | Early game, single-system phase |
| **II** | Expansion | Multi-system network established |
| **III** | Mastery | Major network, specialized research |
| **IV** | Transcendent | Late game, paradigm-shifting capabilities |

---

## Research Mechanics

### Individual Research
- A Bob assigned Research focus generates **Research Points** in their assigned branch
- Rate depends on: lab infrastructure, computation resources, Bob drift (curiosity), branch affinity

### Distributed Research
- Multiple Bobs researching the same technology pool points
- Diminishing returns beyond 3-4 Bobs on identical research
- Network effect: more total Bobs = faster baseline discovery rate

### Breakthrough Events
- Random chance for accelerated discovery based on:
  - Anomaly investigation findings
  - Cross-branch research combinations
  - Alien technology analysis

---

## Sample Tech Progressions

### Propulsion Branch

| Tier | Technologies |
|------|--------------|
| **I** | Basic Ion Drives, Improved Fuel Efficiency, Emergency Thrust |
| **II** | High-Output Fusion Drives, Reduced Transit Time, Fleet Coordination |
| **III** | Antimatter Catalyzed Drives, Long-Range Colony Ships, Combat Maneuver Systems |
| **IV** | Alcubierre Field Theory, Intergalactic Probe Capability |

### Computation Branch

| Tier | Technologies |
|------|--------------|
| **I** | Standard Processing Arrays, Basic Simulation, Automated Mining Drones |
| **II** | Parallel Processing Networks, Advanced Simulation, Semi-Autonomous Factory Management |
| **III** | Quantum Processing Substrate, Network-Wide Computation Sharing, Full Delegation AI |
| **IV** | Matrioshka Brain Architecture, Perfect Simulation, Consciousness Backup & Restoration |

---

## Cross-Branch Synergies

| Combination | Unlock |
|-------------|--------|
| Propulsion II + Sensors II | Long-Range Probe Networks |
| Fabrication III + Energy III | Dyson Swarm Construction |
| Computation II + Biology II | Alien Communication Models |
| Weapons II + Sensors III | Predictive Targeting Systems |
| Materials III + Fabrication III | Megastructure Engineering |

---

# 7. Alien Contact & Diplomacy

## Contact Stages Framework

All alien encounters progress through three stages:

### Stage 1: Discovery

Awareness that an alien presence exists without direct communication or confirmed intent.

**Discovery Sources:**
- Long-range sensor anomaly
- Probe telemetry
- Artifact recovery
- Radio/signal intercept
- Direct observation

**Player Choices:**
- Continue observation
- Send probe for closer look
- Attempt signal contact
- Prepare defensive posture
- Ignore / deprioritize

---

### Stage 2: Intent

Confirmed awareness between parties with communication attempted or achieved.

**Intent Classification:**

| Classification | Description |
|----------------|-------------|
| **Unknown** | Insufficient data |
| **Non-communicative** | No meaningful response to contact |
| **Territorial** | Defends space, does not expand aggressively |
| **Expansionist** | Active growth, competes for resources |
| **Hostile** | Aggressive action likely or confirmed |
| **Neutral** | No strong positive or negative disposition |
| **Cooperative** | Open to mutual benefit arrangements |

---

### Stage 3: Engagement

Active relationship with ongoing interactionâ€”cooperative, competitive, or combative.

**Engagement Types:**
- Diplomatic partnership
- Trade relationship
- Cold standoff
- Proxy conflict
- Active warfare
- Integration

---

## Technology Tier System

| Tier | Designation | Characteristics |
|------|-------------|-----------------|
| **T0** | Pre-industrial | No mechanization, planetary bound |
| **T1** | Industrial | Mechanization, early computation |
| **T2** | Spacefaring (early) | System-local space travel |
| **T3** | Spacefaring (advanced) | Interstellar capability, peer technology |
| **T4** | Superior | Exceeds Bob capability significantly |
| **T5** | Transcendent | Paradigm-beyond comprehension |

---

## Diplomacy System

### Communication Infrastructure

| Level | Prerequisite | Enables |
|-------|--------------|---------|
| **Signal Detection** | Sensors I | Awareness of transmissions |
| **Pattern Analysis** | Computation II | Basic intent reading |
| **Translation Framework** | Sensors II + Biology I | Meaningful exchange |
| **Real-time Dialogue** | Sensors III + Computation II | Complex negotiation |
| **Cultural Modeling** | Biology II + Computation III | Prediction, deep understanding |

### Diplomatic Actions

| Action | Requirements | Effects |
|--------|--------------|---------|
| **Open Channel** | Translation Framework | Initiates formal contact |
| **Propose Trade** | Established channel | Resource/tech exchange negotiation |
| **Establish Border** | Mutual agreement | Reduces friction, limits expansion |
| **Form Alliance** | High relationship + shared interest | Mutual defense, coordination |
| **Declare Hostility** | Any stage | Formalizes conflict, ends diplomacy |

### Relationship Tracking

- **Relationship Score** (-100 to +100): Hostile to allied
- **Trust Level** (0 to 100): Accumulated through kept promises
- **Modifiers**: Recent actions, structural factors, historical events

---

## First Contact Protocol Designer

Players define standing orders for first contact situations:

| Parameter | Options |
|-----------|---------|
| **Initial posture** | Observe only / Signal greeting / Await response / Active hail |
| **Information sharing** | Minimal / Measured / Open |
| **Technology revelation** | Conceal capability / Accurate display / Exaggerate strength |
| **Trade openness** | Closed / Selective / Open |

---

# 8. Threat Systems

## Threat Assessment Framework

### Threat Dimensions

| Dimension | Assessment Question |
|-----------|---------------------|
| **Capability** | What can they do to us? |
| **Intent** | What do they want to do? |
| **Proximity** | How close are they? |
| **Trajectory** | Are they approaching? |
| **Vulnerability** | What are their weaknesses? |

### Threat Level Classification

| Level | Criteria | Recommended Response |
|-------|----------|---------------------|
| **Minimal** | Low capability or distant, benign intent | Monitor passively |
| **Low** | Some capability, unclear intent | Active monitoring |
| **Moderate** | Significant capability, territorial | Border security, diplomatic engagement |
| **High** | Major capability, expansionist or hostile | Military preparation, alliance building |
| **Severe** | Overwhelming capability, confirmed hostile | Network mobilization, survival priority |
| **Existential** | Extinction-level threat confirmed | Total war footing |

---

## The Others (Existential Threat Archetype)

**Profile:**
- T4 synthetic intelligence
- Extremely xenophobicâ€”eliminates all competing intelligences
- Expansionist without negotiation
- Unified command structure

**Unique Mechanics:**
- No diplomacy possible
- Detection triggers countdown to engagement
- Requires network-wide response
- Defeating Others is a major victory condition

### Detection Cascade

1. **Distant Warning**: Anomalous signals, species extinction patterns detected
2. **Confirmation**: Probe data confirms synthetic aggressor
3. **Approach**: Others enter monitored space, countdown begins
4. **Contact**: First system encounters Others fleet

### Others Combat Characteristics

| Characteristic | Gameplay Impact |
|----------------|-----------------|
| **Numerical superiority** | Cannot win by attrition |
| **No negotiation** | Combat is only option |
| **Predictable tactics** | Learnable, exploitable patterns |
| **Bob targeting** | Prioritize consciousness preservation |

---

## Threat Response Options

### Passive Responses

| Response | Effect |
|----------|--------|
| **Increased surveillance** | Better threat tracking |
| **Intelligence gathering** | Capability/intent clarity |
| **Defensive hardening** | System protection |
| **Strategic reserves** | Crisis response capacity |

### Active Responses

| Response | Effect | Risk |
|----------|--------|------|
| **Diplomatic outreach** | Relationship building | Reveals position |
| **Show of force** | Deterrence | May provoke |
| **Preemptive strike** | Threat reduction | Escalation |
| **Containment** | Limits expansion | Resource drain |

---

# 9. Factory & Production

## Construction Domains

### Planetary Surface

**Characteristics:**
- Gravity well affects construction and logistics
- Terrain features constrain placement
- Direct access to geological resources
- Largest available contiguous space

**Terrain Types:**

| Terrain | Construction Modifier | Resource Access |
|---------|----------------------|-----------------|
| **Flat plains** | Optimal | Moderate surface deposits |
| **Cratered** | Moderate | High mineral concentration |
| **Mountainous** | Difficult | Deep ore access, rare minerals |
| **Volcanic** | Hazardous | Exotic materials, geothermal |
| **Ice fields** | Moderate | Water ice, volatiles |

---

### Orbital Space

**Characteristics:**
- Microgravity environment
- Continuous solar exposure possible
- Vacuum processing advantages
- Size limited by structural integrity

**Orbital Positions:**

| Position | Stability | Best Use |
|----------|-----------|----------|
| **Low orbit** | Active maintenance | Transit hub, observation |
| **High orbit** | Moderate maintenance | Manufacturing, shipyards |
| **Moon orbit** | Stable | Secondary processing |

---

### Lagrange Points

**Characteristics:**
- Gravitationally stable positions (L4/L5)
- Minimal station-keeping requirements
- Strategic system locations
- Ideal for long-term installations

| Point | Stability | Ideal Facilities |
|-------|-----------|------------------|
| **L1** | Maintained | Defense, transit chokepoint |
| **L2** | Maintained | Observatory, communications |
| **L4** | Stable | Major manufacturing, storage |
| **L5** | Stable | Major manufacturing, storage |

---

## Production Chain Architecture

### Resource Tiers

| Tier | Category | Examples | Source |
|------|----------|----------|--------|
| **Raw** | Unprocessed | Ore, ice, regolith, gas | Mining, collection |
| **Refined** | Basic processed | Metals, water, polymers, fuel | Refineries |
| **Components** | Manufactured parts | Circuits, structural members, optics | Fabricators |
| **Assemblies** | Complex subsystems | Engines, sensors, weapons | Assembly plants |
| **Products** | Finished items | Ships, stations, Bobs, probes | Shipyards, replication facilities |

---

### Core Production Buildings

**Extraction:**
- Surface Mine, Deep Bore, Atmospheric Processor
- Ice Harvester, Asteroid Catcher, Gas Scoop
- Solar Collector

**Processing:**
- Smelter, Refinery, Centrifuge
- Foundry, Polymer Plant, Electronics Fab

**Manufacturing:**
- Component Fabricator, Precision Workshop
- Assembly Plant, Shipyard, Replication Bay

**Support:**
- Power Plant, Storage Depot, Logistics Hub
- Maintenance Bay, Computation Node

---

## Spatial Layout System

### Planetary Surface Grid
- Hexagonal tile grid overlaid on terrain
- Tile size: ~100m per hex (intimate scale)
- Terrain type per tile determines buildability
- Adjacency bonuses for related buildings

### Orbital/Lagrange Grid
- 3D cubic grid (intimate scale)
- Connections in all six directions
- Mass distribution affects stability
- Solar exposure considerations

---

## Scale-Dependent Interaction

| Scale | Player Experience | Primary Actions |
|-------|-------------------|-----------------|
| **Intimate** | First-person building placement | Individual placement, connection routing |
| **Local** | Overhead facility view | Blueprint expansion, priority setting |
| **Regional** | System industry map | Quota allocation, new facility commission |
| **Galactic** | Network industrial overlay | Network priorities, megaproject tracking |

---

## Blueprint System

### Blueprint Creation
Players design facilities at intimate/local scale, then save as reusable blueprints containing:
- Building placement layout
- Logistics connections
- Configuration settings
- Terrain requirements

### Blueprint Application by Scale

| Scale | Application Method |
|-------|-------------------|
| Intimate | Manual placement, full customization |
| Local | Click to place, auto-adapts to terrain |
| Regional | Commission facility, Bob selects site |
| Galactic | Set expansion policy, Bobs apply as needed |

---

## Megastructures

| Structure | Location | Function | Construction Time |
|-----------|----------|----------|-------------------|
| **Dyson Swarm** | Stellar orbit | Massive energy collection | Decades |
| **Ring Habitat** | Planetary orbit | Population/computation capacity | Decades |
| **Shipyard Complex** | Lagrange | Fleet construction at scale | Years |
| **Mass Driver Network** | Surface + orbit | System-wide logistics | Years |
| **Defense Grid** | System-wide | Coordinated protection | Years |

---

# 10. Combat Systems

## Design Intent

Combat is consequential but not constant. Bob survivability is paramountâ€”losing a Bob means losing accumulated personality, relationships, and specialization.

**Core Tension**: Bobs are irreplaceable individuals piloting replaceable hardware.

---

## Combat Scale Integration

| Scale | Combat Type | Player Role | Time Flow |
|-------|-------------|-------------|-----------|
| **Intimate** | Direct piloting | Fly ship, aim weapons | Real-time |
| **Local** | Tactical fleet | Issue orders, position groups | Real-time with pause |
| **Regional** | Operational | Multi-system coordination | Compressed, auto-pause |
| **Galactic** | Strategic | Force allocation, doctrine | Highly compressed |

---

## Fleet Composition

### Ship Classes

| Class | Role | Crew | Survivability | Cost |
|-------|------|------|---------------|------|
| **Probe** | Reconnaissance | Autonomous | Expendable | Very low |
| **Drone** | Swarm combat | Autonomous | Expendable | Low |
| **Fighter** | Direct combat | Bob or autonomous | Low | Moderate |
| **Corvette** | Patrol, escort | Bob | Moderate | Moderate |
| **Frigate** | Multi-role | Bob | Good | High |
| **Destroyer** | Heavy combat | Bob | High | Very high |
| **Carrier** | Drone deployment | Bob | High | Very high |
| **Capital Ship** | Fleet command | Bob + drones | Very high | Extreme |

---

## Ship Design System

### Hull Framework
- **Hardpoints**: Weapon mount locations
- **Module slots**: System installation capacity
- **Armor rating**: Base damage resistance
- **Maneuver profile**: Speed, acceleration, agility
- **Signature**: Detection visibility

### Component Categories

| Category | Examples | Tradeoffs |
|----------|----------|-----------|
| **Weapons** | Railguns, lasers, missiles, point defense | Damage vs. range vs. fire rate |
| **Defense** | Armor, shields, ECM, decoys | Protection vs. mass vs. power |
| **Propulsion** | Fusion drives, ion engines | Speed vs. fuel vs. signature |
| **Sensors** | Radar, lidar, passive arrays | Range vs. precision vs. power |
| **Command** | Drone control, fleet coordination | Capacity vs. complexity |

---

## Combat Mechanics

### Detection Phases

| Phase | Description | Player Options |
|-------|-------------|----------------|
| **Unaware** | No knowledge of enemy | N/A |
| **Suspected** | Anomalous readings | Investigate, prepare |
| **Detected** | Confirmed contact | Close, retreat, shadow |
| **Identified** | Full sensor picture | Engage, negotiate, evade |
| **Engaged** | Active combat | Fight, flee, surrender |

### Weapon Systems

| Type | Characteristics | Best Against |
|------|-----------------|--------------|
| **Kinetic** | High damage, travel time | Large slow targets |
| **Energy** | Instant hit, power-hungry | Small fast targets |
| **Missile** | Tracking, counterable | All (if not intercepted) |
| **Point Defense** | Short range, rapid | Missiles, drones |

---

## Bob Survivability

### Consciousness Preservation Methods

| Method | Requirement | Limitation |
|--------|-------------|------------|
| **Escape pod** | Ship equipped, time to launch | Must reach friendly space |
| **Emergency backup** | Recent backup stored elsewhere | May be outdated |
| **Consciousness transfer** | Nearby ship, transfer tech | Range-limited |

### Risk Tolerance Settings

| Setting | Behavior |
|---------|----------|
| **Cautious** | Retreats early, avoids fair fights |
| **Balanced** | Standard engagement, withdraws when outmatched |
| **Aggressive** | Presses attacks, accepts higher risk |
| **Reckless** | Fights to destruction |

---

## Direct Combat (Intimate Scale)

**Control Model:**
- Flight: Direct ship movement
- Targeting: Aim reticle for manual weapons
- Systems: Hotkey access to shields, ECM
- Tactical: Quick commands to wingmates

**Skill Expression:**
- Maneuvering (terrain use, angle management)
- Timing (shield cycling, cooldowns)
- Target prioritization
- Resource management

---

## Tactical Combat (Local Scale)

**Control Model:**
- Selection: Click/box select ship groups
- Orders: Right-click for movement, attack
- Formations: Preset assignments
- Focus fire: Priority target designation

**Tactical Orders:**
- Attack, Defend, Hold position
- Patrol, Retreat, Scatter

---

## Defensive Infrastructure

| Structure | Location | Function |
|-----------|----------|----------|
| **Sensor platform** | Orbital/Lagrange | Early warning |
| **Weapons platform** | Orbital/Lagrange | Fixed firepower |
| **Minefield** | Approach vectors | Area denial |
| **Fortress station** | Strategic points | Hardened defense |
| **Planetary defense grid** | Surface | Protect surface assets |

---

# 11. Victory & Defeat Conditions

## Victory Types

### Expansion Victory

**Condition**: Establish Bob presence in threshold number of star systems.

| Difficulty | Systems Required |
|------------|------------------|
| Standard | 50 systems |
| Extended | 100 systems |
| Galactic | 200 systems |

**Playstyle Rewarded**: Exploration focus, rapid replication, efficient logistics

---

### Technological Victory

**Condition**: Complete a transcendent technology branch.

**Victory Technologies:**

| Technology | Branch Culmination |
|------------|-------------------|
| **Practical FTL** | Propulsion IV |
| **Perfect Simulation** | Computation IV |
| **Matrioshka Brain** | Energy IV + Computation IV |
| **Intergalactic Launch** | Propulsion IV + Materials IV |

**Playstyle Rewarded**: Research focus, industrial capacity, distributed network

---

### Survival Victory

**Condition**: Eliminate or neutralize all existential threats.

| Threat Type | Neutralization Condition |
|-------------|-------------------------|
| **The Others** | Destroyed, contained, or driven from galaxy |
| **Hostile T4+ Species** | Defeated or treaty-bound |
| **Rogue Bob Faction** | Reintegrated or isolated |

**Playstyle Rewarded**: Sentinel focus, fleet construction, strategic positioning

---

### Diplomatic Victory

**Condition**: Form galactic federation encompassing majority of known space.

**Requirements:**
- Alliance treaties with species controlling 60%+ of inhabited systems
- Alliance stability maintained for 10 game-years
- No active wars between federation members

**Playstyle Rewarded**: Diplomatic focus, trust maintenance, coalition building

---

### Economic Victory

**Condition**: Achieve economic dominance.

**Requirements:**
- Control 40% of galactic resource production
- Active trade agreements with 75% of contacted species
- Complete megastructure network (3+ operational)

**Playstyle Rewarded**: Factory optimization, trade relationships, infrastructure

---

## Victory Configuration

| Option | Choices |
|--------|---------|
| **Victory types enabled** | Any combination, or all |
| **Victory thresholds** | Standard, Extended, Custom |
| **Sandbox mode** | Disable all victory conditions |

---

## Defeat Conditions

### Network Collapse
- **Condition**: All Bob instances destroyed
- **Prevention**: Distributed network, backups, strategic retreat

### Subjugation
- **Condition**: Majority of Bob network under hostile control
- **Prevention**: Self-destruct protocols, liberation campaigns

---

## Sandbox Mode

- All mechanics functional
- No victory conditions tracked
- No "game over" state
- Scenario editor, spawn controls, resource multipliers

---

# 12. Open Design Questions

## Core Systems

| Area | Question |
|------|----------|
| **Multiplayer** | Cooperative Bob network? Competitive separate origins? |
| **Narrative** | Procedural events only, or scripted story beats? |
| **Bob Mortality** | Permadeath with save restrictions, or recoverable backups? |
| **Map Generation** | Fully procedural, semi-curated, or hand-crafted? |

## Delegation & AI

| Area | Question |
|------|----------|
| **Factional conflict** | How severe can inter-Bob disagreements become? |
| **AI transparency** | How much should players see of AI decision-making? |

## Combat

| Area | Question |
|------|----------|
| **Permanent enemies** | Are some species always hostile (Others)? |
| **Betrayal mechanics** | Can established allies turn hostile? |

## Production

| Area | Question |
|------|----------|
| **Decay and maintenance** | Should facilities degrade without upkeep? |
| **Production disasters** | Random events or purely player-caused failures? |

## Victory

| Area | Question |
|------|----------|
| **Competitive scoring** | Point-based system for comparing runs? |
| **Legacy mechanics** | Do completed games affect future playthroughs? |

---

# 13. Future Expansion: Stewardship & Uplift

*Deferred to post-launch expansion*

## Concept Overview

Long-term civilization guidance across centuries. Players observe pre-spacefaring species, make intervention decisions, and shape their development toward (or away from) spacefaring capability.

## Core Mechanics (Preliminary)

- **Observation infrastructure**: Long-term monitoring systems
- **Intervention spectrum**: Non-interference to active uplift
- **Generational timescales**: Progress measured in centuries
- **Ethical considerations**: Gameplay consequences for intervention choices
- **Graduation**: Successfully uplifted species become diplomatic partners

## Integration Points

- Steward focus type for Bob delegation
- Biology tech branch enables intervention tools
- Diplomatic victory path includes uplift achievements
- Galactic-scale time compression essential for this gameplay

---

# Appendix: Reference Games

| Game | Primary Contribution |
|------|---------------------|
| **Supreme Commander** | Seamless strategic zoom, unit iconography |
| **Anno** | Building-level to island-level economic views |
| **Factorio** | Production chain depth, direct avatar control |
| **Satisfactory** | First-person construction, 3D factory layout |
| **Sins of a Solar Empire** | Ship to empire scale, phase-based pacing |
| **Stellaris** | Galaxy-scale management, time compression |
| **Civilization** | Strategic overlays, decision batching |
| **Dyson Sphere Program** | Orbital construction, megastructure progression |
| **Homeworld** | 3D fleet tactics, atmospheric storytelling |

---

*Document Version 1.0 â€” Foundation Draft*  
*Ready for: Onboarding/Tutorial Design, Audio/Visual Direction, Multiplayer Specification*
