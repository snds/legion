# Bobiverse: Replication Protocol
## GDD Expansion â€” Factory & Production Systems

---

## Design Intent

Production infrastructure forms the material backbone of Bob expansion. The factory system rewards engagement at any depth: players who enjoy optimization can spend hours perfecting a single facility's layout, while strategic players can delegate industrial goals and focus elsewhere. Physical placement mattersâ€”terrain, gravity, orbital mechanics, and logistics routing create meaningful spatial puzzles.

**Core Principle**: Zoom scale determines interaction granularity, not capability. A player at galactic scale has the same production potential as one at intimate scaleâ€”they're just engaging differently.

---

# Part 1: Construction Domains

Factories exist in three distinct physical domains, each with unique constraints and advantages.

---

## Domain: Planetary Surface

**Characteristics:**
- Gravity well affects construction and logistics
- Terrain features constrain placement
- Atmosphere (if present) enables/restricts certain processes
- Direct access to geological resources
- Weather and seismic considerations
- Largest available contiguous space

### Terrain Types

| Terrain | Construction Modifier | Resource Access | Special Consideration |
|---------|----------------------|-----------------|----------------------|
| **Flat plains** | Optimal | Moderate surface deposits | Ideal for large facilities |
| **Cratered** | Moderate | High mineral concentration | Work around obstacles |
| **Mountainous** | Difficult | Deep ore access, rare minerals | Vertical logistics challenge |
| **Volcanic** | Hazardous | Exotic materials, geothermal | Heat management required |
| **Ice fields** | Moderate | Water ice, volatiles | Temperature regulation |
| **Liquid bodies** | Restricted | Dissolved minerals, cooling | Floating/underwater facilities |

### Surface Construction Advantages
- Stable foundation for heavy industry
- Easier thermal management (ground sink)
- Protection from micrometeorites
- Scalable to massive complexes
- Lower energy cost for local transport

### Surface Construction Constraints
- Launch cost for orbital export
- Terrain navigation for logistics
- Atmospheric corrosion (some worlds)
- Gravity penalty on certain processes
- Day/night cycles affect solar collection

---

## Domain: Orbital Space

**Characteristics:**
- Microgravity environment
- Continuous solar exposure possible
- Vacuum processing advantages
- Orbital mechanics govern positioning
- Station-keeping energy requirements
- Size limited by structural integrity

### Orbital Positions

| Position | Stability | Access | Best Use |
|----------|-----------|--------|----------|
| **Low orbit** | Active maintenance | Quick surface access | Transit hub, observation |
| **High orbit** | Moderate maintenance | System-wide access | Manufacturing, shipyards |
| **Planetary ring** | Material-rich but hazardous | Ring resources | Specialized extraction |
| **Moon orbit** | Stable, varied options | Lunar resources | Secondary processing |

### Orbital Construction Advantages
- Zero-g manufacturing (perfect crystals, alloys)
- Unobstructed solar collection
- No atmospheric drag on large structures
- Direct interplanetary shipping
- Vacuum processes (no contamination)

### Orbital Construction Constraints
- All materials must be lifted or captured
- Thermal management via radiation only
- Structural limits without gravity
- Debris collision risk
- Station-keeping fuel consumption

---

## Domain: Lagrange Points

**Characteristics:**
- Gravitationally stable positions
- Minimal station-keeping requirements
- Strategic system locations
- Limited number per planetary body
- Ideal for long-term installations

### Lagrange Point Types

| Point | Stability | Strategic Value | Ideal Facilities |
|-------|-----------|-----------------|------------------|
| **L1** | Unstable (maintained) | Between bodies, transit chokepoint | Customs, defense, relay |
| **L2** | Unstable (maintained) | Far-side access, deep space view | Observatory, communications |
| **L3** | Unstable (maintained) | Opposite side of orbit | Early warning, hidden reserve |
| **L4** | Stable | Leading orbital position | Major manufacturing, storage |
| **L5** | Stable | Trailing orbital position | Major manufacturing, storage |

### Lagrange Construction Advantages
- Near-zero station-keeping cost (L4/L5)
- Strategic positioning for logistics
- Ideal for megastructures
- Clear shipping lanes
- Defensible chokepoints

### Lagrange Construction Constraints
- Distance from primary resources
- Limited positions available
- Long transit times from surface
- High initial setup investment
- Valuable targets in conflict

---

# Part 2: Production Chain Architecture

## Resource Tiers

Production follows a tiered refinement model:

| Tier | Category | Examples | Source |
|------|----------|----------|--------|
| **Raw** | Unprocessed extraction | Ore, ice, regolith, gas | Mining, collection |
| **Refined** | Basic processed materials | Metals, water, polymers, fuel | Refineries |
| **Components** | Manufactured parts | Circuits, structural members, optics | Fabricators |
| **Assemblies** | Complex subsystems | Engines, sensors, weapons, computers | Assembly plants |
| **Products** | Finished items | Ships, stations, Bobs, probes | Shipyards, replication facilities |

---

## Core Production Buildings

### Extraction Facilities

| Facility | Domain | Input | Output | Notes |
|----------|--------|-------|--------|-------|
| **Surface Mine** | Planetary | Terrain deposit | Raw ore | Terrain-dependent yield |
| **Deep Bore** | Planetary | Deep geology | Rare raw materials | High energy, high yield |
| **Atmospheric Processor** | Planetary (atmo) | Atmosphere | Gases, volatiles | Passive collection |
| **Ice Harvester** | Any | Ice deposits/rings | Water ice, volatiles | Temperature dependent |
| **Asteroid Catcher** | Orbital/Lagrange | Passing asteroids | Raw materials | Requires tracking |
| **Gas Scoop** | Orbital (gas giant) | Upper atmosphere | Hydrogen, helium, exotics | Continuous operation |
| **Solar Collector** | Any (space) | Sunlight | Energy | Distance-dependent output |

### Processing Facilities

| Facility | Domain | Input | Output | Notes |
|----------|--------|-------|--------|-------|
| **Smelter** | Any | Raw ore | Refined metals | Energy-intensive |
| **Refinery** | Any | Raw materials | Refined chemicals | Multiple output types |
| **Centrifuge** | Orbital preferred | Mixed materials | Separated components | Zero-g advantage |
| **Foundry** | Planetary preferred | Refined metals | Shaped stock | Gravity assists casting |
| **Polymer Plant** | Any | Organic raw, chemicals | Plastics, composites | Atmosphere useful |
| **Electronics Fab** | Orbital preferred | Refined materials | Circuits, chips | Clean vacuum environment |

### Manufacturing Facilities

| Facility | Domain | Input | Output | Notes |
|----------|--------|-------|--------|-------|
| **Component Fabricator** | Any | Refined materials | Standard components | Modular output |
| **Precision Workshop** | Orbital preferred | Components | High-spec parts | Zero-g precision |
| **Assembly Plant** | Any | Components | Subsystem assemblies | Layout-intensive |
| **Shipyard** | Orbital/Lagrange | Assemblies | Spacecraft | Large footprint |
| **Replication Bay** | Any | Assemblies + computation | New Bob units | Highest complexity |

### Support Facilities

| Facility | Function | Notes |
|----------|----------|-------|
| **Power Plant** | Energy generation | Fusion, fission, solar options |
| **Storage Depot** | Resource buffering | Prevents production stalls |
| **Logistics Hub** | Route optimization | Reduces transport overhead |
| **Maintenance Bay** | Facility upkeep | Prevents degradation |
| **Computation Node** | Processing support | Enables automation, research |

---

## Production Chain Examples

### Basic Metal Production
```
Surface Mine â†’ Raw Ore
    â†“
Smelter â†’ Refined Metal
    â†“
Foundry â†’ Metal Stock
    â†“
Component Fabricator â†’ Structural Components
```

### Electronics Production
```
Surface Mine â†’ Raw Ore (silicon, rare earths)
    â†“
Refinery â†’ Refined Silicon, Trace Elements
    â†“
Electronics Fab (orbital) â†’ Circuit Boards
    â†“
Precision Workshop â†’ Processor Units
```

### Ship Construction
```
Multiple Component Fabricators â†’ Structural, Mechanical, Electronic Components
    â†“
Assembly Plants â†’ Engine Assembly, Hull Sections, Sensor Packages
    â†“
Shipyard (Lagrange) â†’ Completed Vessel
```

### Bob Replication
```
All Assembly Types â†’ Structural, Computational, Propulsion Assemblies
    â†“
Replication Bay + Massive Computation â†’ New Bob Instance
    â†“
Consciousness Fork (from parent Bob)
```

---

# Part 3: Spatial Layout System

## Grid and Placement

### Planetary Surface

**Grid System:**
- Hexagonal tile grid overlaid on terrain
- Tile size: ~100m per hex (intimate scale)
- Terrain type per tile determines buildability
- Elevation data affects connections

**Placement Rules:**
- Buildings occupy 1-7 hexes depending on size
- Must respect terrain constraints
- Adjacency bonuses for related buildings
- Road/conveyor connections between facilities
- Buffer zones required for hazardous facilities

**Terrain Modifiers:**

| Terrain Feature | Effect |
|-----------------|--------|
| Flat ground | Standard construction |
| Slope (mild) | +10% construction cost |
| Slope (steep) | Unbuildable or +50% cost |
| Crater rim | Defensive bonus, logistics penalty |
| Crater floor | Protected, limited expansion |
| Resource deposit | Required for extraction buildings |
| Liquid (shallow) | Cooling bonus, limited buildings |
| Liquid (deep) | Specialized construction only |

### Orbital/Lagrange Space

**Grid System:**
- 3D cubic grid (intimate scale)
- Connections in all six directions
- No terrain constraints
- Structural integrity limits total mass

**Placement Rules:**
- Modules attach at connection points
- Core structure required first
- Mass distribution affects stability
- Solar exposure considerations
- Docking ports face outward

**Structural Considerations:**

| Factor | Effect |
|--------|--------|
| Total mass | Station-keeping cost |
| Mass balance | Rotation stability |
| Connection density | Structural integrity |
| Surface area | Thermal radiation capacity |
| Docking ports | Logistics throughput |

---

## Logistics Networks

### Surface Transport

| Method | Throughput | Range | Cost | Best For |
|--------|------------|-------|------|----------|
| **Conveyor** | High | Short | Low | Adjacent facilities |
| **Road (wheeled)** | Moderate | Medium | Low | Flexible routing |
| **Rail** | Very high | Long | Moderate | Bulk transport |
| **Pipeline** | High (liquids/gas) | Long | Moderate | Fluid resources |
| **Aerial drone** | Low | Any | High | Low-volume, urgent |

### Space Transport

| Method | Throughput | Range | Cost | Best For |
|--------|------------|-------|------|----------|
| **Umbilical** | Moderate | Adjacent | Very low | Station modules |
| **Cargo drone** | Low | Intra-orbital | Low | Small deliveries |
| **Shuttle** | Moderate | Surface-orbit | Moderate | Regular runs |
| **Freighter** | High | Inter-orbital | Moderate | Bulk transport |
| **Mass driver** | Very high | Fixed endpoints | High capital, low operational | Surface to orbit |

### Logistics Hub Mechanics

Logistics Hubs optimize routing:
- Define catchment radius
- Auto-assign transport methods
- Balance loads across routes
- Priority queue management
- Bottleneck identification

---

## Adjacency and Bonuses

### Production Adjacency

| Pairing | Bonus | Reason |
|---------|-------|--------|
| Smelter + Foundry | +15% throughput | Hot metal transfer |
| Refinery + Polymer Plant | +10% efficiency | Direct chemical feed |
| Electronics Fab + Precision Workshop | +20% quality | Immediate integration |
| Assembly Plant + Shipyard | +10% build speed | Reduced transport |
| Any + Storage Depot | Buffer capacity | Prevents stalls |
| Any + Computation Node | +5% efficiency | Optimized scheduling |

### Negative Adjacency

| Pairing | Penalty | Reason |
|---------|---------|--------|
| Electronics Fab + Smelter | -20% quality | Contamination |
| Replication Bay + Heavy Industry | -10% success | Vibration interference |
| Storage + Hazardous Process | Risk event | Safety concern |

---

# Part 4: Scale-Dependent Interaction

## Intimate Scale (Direct Placement)

**Player Experience:**
- First-person or close third-person view
- Individual building placement
- Connection routing by hand
- Real-time construction observation
- Direct troubleshooting

**Interface Elements:**
- Building palette (hotkey or radial menu)
- Ghost placement preview
- Terrain/grid overlay toggle
- Connection tool for logistics
- Bulldoze/relocate tool

**Available Actions:**
- Place individual buildings
- Route specific connections
- Adjust building configurations
- Repair damaged structures
- Optimize layouts manually

**Information Displayed:**
- Per-building production rates
- Individual connection throughput
- Local resource inventory
- Building status indicators
- Bottleneck highlighting

---

## Local Scale (Facility Management)

**Player Experience:**
- Orbital/overhead view of entire facility complex
- Buildings as detailed icons
- Logistics networks visible as flow lines
- Time compression available

**Interface Elements:**
- Facility production summary
- Aggregate input/output display
- Efficiency metrics dashboard
- Alert panel for issues
- Blueprint save/load

**Available Actions:**
- Expand facilities with blueprints
- Set production priorities
- Adjust output allocations
- Review and resolve alerts
- Compare efficiency metrics

**Information Displayed:**
- Facility-wide throughput
- Resource balance (surplus/deficit)
- Utilization percentages
- Logistics network status
- Export/import flows

---

## Regional Scale (System Industry)

**Player Experience:**
- System map showing all production locations
- Facilities as status nodes
- Inter-facility flows as network lines
- Significant time compression

**Interface Elements:**
- System production overview
- Resource flow diagram
- Capacity allocation panel
- Inter-facility logistics manager
- Industrial expansion planner

**Available Actions:**
- Allocate production quotas
- Set inter-facility priorities
- Commission new facilities (blueprint-based)
- Designate specializations
- Balance system economy

**Information Displayed:**
- System-wide production totals
- Import/export with other systems
- Capacity headroom
- Bottleneck locations
- Growth projections

---

## Galactic Scale (Network Industry)

**Player Experience:**
- Galaxy map with industrial overlay
- Systems as production nodes
- Inter-system trade routes
- High time compression (years)

**Interface Elements:**
- Network production dashboard
- Cross-system resource flows
- Industrial priority matrix
- Strategic resource alerts
- Megaproject progress

**Available Actions:**
- Set network-wide priorities
- Allocate systems to specializations
- Commission megaprojects
- Adjust inter-system trade policy
- Strategic reserve management

**Information Displayed:**
- Total network production capacity
- Strategic resource inventories
- Choke points and vulnerabilities
- Long-term trend projections
- Victory condition resource progress

---

# Part 5: Autonomous Production

## Delegation Integration

Industrial Bobs (delegation focus) manage production autonomously based on directives.

### Directive Types

| Directive | Bob Behavior |
|-----------|--------------|
| **Maximize output** | Expand facilities, optimize throughput |
| **Maintain stockpile** | Produce to target levels, then idle |
| **Support network** | Prioritize export requests |
| **Self-sufficient** | Balance production for local needs |
| **Minimize footprint** | Efficient designs, no expansion |
| **Prepare for growth** | Build excess capacity |

### Autonomous Construction

When delegated, Industrial Bobs can:
- Select sites for new facilities
- Choose appropriate facility types
- Apply blueprints from library
- Route logistics connections
- Expand based on demand signals

**Quality vs. Optimization:**
- Low autonomy: Follows player blueprints exactly
- Medium autonomy: Adapts blueprints to local conditions
- High autonomy: Designs facilities independently

**Player Review:**
- Optionally preview autonomous construction plans
- Approve/modify before construction begins
- Or allow construction without review (highest autonomy)

---

## Interrupt Thresholds

Players set conditions that escalate to their attention:

### Production Interrupts

| Condition | Default Behavior | Configurable |
|-----------|------------------|--------------|
| Resource shortage | Alert at Regional scale | Threshold adjustable |
| Facility damaged | Alert at Local scale | Can suppress |
| Production target met | Notification only | Can escalate |
| New facility completed | Notification only | Can escalate |
| Expansion proposal | Alert at Regional scale | Approval required or auto |
| Efficiency drop >20% | Alert at Local scale | Threshold adjustable |
| Logistics failure | Alert at Local scale | Always alerts |

### Interrupt Routing

- Alerts queue based on player's current zoom scale
- Critical alerts (facility loss, major shortage) override
- Players can batch-review alerts when changing scales
- "Snooze" option delays non-critical alerts

---

## Blueprint System

### Blueprint Creation

Players design facilities at intimate/local scale, then save as reusable blueprints.

**Blueprint Contains:**
- Building placement layout
- Logistics connections
- Configuration settings
- Terrain requirements
- Resource requirements

### Blueprint Library

- Personal library (player created)
- Network library (shared across Bobs)
- Template library (pre-designed efficient layouts)

### Blueprint Application

| Scale | Application Method |
|-------|-------------------|
| Intimate | Manual placement, full customization |
| Local | Click to place, auto-adapts to terrain |
| Regional | Commission facility, Bob selects site |
| Galactic | Set expansion policy, Bobs apply as needed |

### Blueprint Evolution

Industrial Bobs can propose blueprint improvements:
- Efficiency optimizations discovered
- Adaptations to local conditions
- Player can adopt into library or reject

---

# Part 6: Megastructures

Late-game production includes system-scale construction projects.

## Megastructure Types

| Structure | Location | Function | Construction Time |
|-----------|----------|----------|-------------------|
| **Dyson Swarm** | Stellar orbit | Massive energy collection | Decades |
| **Ring Habitat** | Planetary orbit | Population/computation capacity | Decades |
| **Shipyard Complex** | Lagrange | Fleet construction at scale | Years |
| **Mass Driver Network** | Surface + orbit | System-wide logistics | Years |
| **Computation Megaplex** | Any | Network-wide processing | Years |
| **Defense Grid** | System-wide | Coordinated protection | Years |

## Megastructure Construction

**Phases:**
1. **Planning**: Resource survey, site selection, blueprint design
2. **Foundation**: Initial infrastructure, support facilities
3. **Core Construction**: Primary structure assembly
4. **Expansion**: Scaling to full capacity
5. **Integration**: Connection to network systems

**Management:**
- Progress tracked at Regional/Galactic scale
- Component production distributed across network
- Dedicated Bob team assigned
- Player milestones and decision points

---

## Open Design Questions

1. **Decay and maintenance**: Should facilities degrade without upkeep, or remain static once built?
2. **Hostile environment construction**: Special mechanics for extreme planets (high radiation, crushing pressure)?
3. **Alien factory integration**: Can captured/traded alien facilities be operated or reverse-engineered?
4. **Production disasters**: Random events (explosions, contamination) or purely player-caused failures?
5. **Aesthetic customization**: Player choice in facility appearance, or purely functional?
