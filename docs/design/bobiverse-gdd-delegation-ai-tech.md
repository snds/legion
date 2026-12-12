# Bobiverse: Replication Protocol
## GDD Expansion â€” Delegation, AI Behavior & Tech Tree

---

# Part 1: Delegation System

## Design Intent

As the Bob network grows, direct control of every instance becomes impossible. The delegation system transforms this constraint into meaningful gameplay: players shape *how* their Bobs behave rather than *what* they do moment-to-moment. Each Bob develops a functional identity based on their assigned focus and local context.

---

## System Focus Assignment

When a Bob is delegated, the player assigns a **System Focus**â€”the primary mission profile that governs autonomous behavior.

| Focus Type | Description | Behavioral Priority |
|------------|-------------|---------------------|
| **Research** | Skunkworks operation, tech advancement | Build labs, run simulations, pursue assigned research branches |
| **Exploration** | Survey, probe launches, anomaly investigation | Maximize system coverage, launch interstellar scouts, catalog discoveries |
| **Industrial** | Resource extraction, manufacturing | Optimize production chains, stockpile materials, fulfill network requests |
| **Sentinel** | Defense, early warning, military readiness | Patrol, fortify, maintain fleet strength, monitor threat vectors |
| **Steward** | Civilization observation, uplift programs | Long-term cultural monitoring, minimal intervention, guide development |
| **Diplomatic** | Alien contact, negotiation, trade | Establish communication, manage relations, broker agreements |

---

## Autonomy Levels

Within each focus, players set an **Autonomy Level** determining how much latitude the Bob has.

| Level | Name | Behavior |
|-------|------|----------|
| **1** | Directive | Executes only explicit orders; queues decisions for player approval |
| **2** | Guided | Follows focus within tight parameters; flags exceptions |
| **3** | Independent | Pursues focus goals freely; reports significant events |
| **4** | Autonomous | Full self-direction; player receives summaries only |

**Tradeoff**: Higher autonomy reduces cognitive load but increases drift potential and surprise outcomes.

---

## Standing Orders

Players configure **Standing Orders**â€”conditional instructions that persist across play sessions.

**Order Categories:**

- **Resource Thresholds**: "Maintain 10,000 units of processed metals before exporting"
- **Threat Response**: "If hostiles detected, escalate to Sentinel posture and alert network"
- **Expansion Triggers**: "When system fully surveyed, begin replication sequence"
- **Communication Protocols**: "Share all research findings with [Bob Group] weekly"
- **Intervention Limits**: "Do not contact pre-spacefaring species without approval"

**Order Conflicts**: When standing orders contradict, the Bob follows priority ranking set by player. Unresolvable conflicts generate an alert.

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

### Handoff Moment
When transitioning from direct control to delegation:
1. System prompts for focus assignment
2. Player reviews current projects/queues
3. Standing orders confirmation
4. Bob acknowledges with personality-appropriate response
5. Control releases; Bob begins autonomous operation

---

# Part 2: AI Behavior System

## Design Intent

Delegated Bobs exhibit believable, productive behavior that reflects their focus assignment while developing recognizable patterns over time. The AI creates emergent stories through consistent autonomous action.

---

## Behavior Architecture

### Focus Behavior Trees

Each System Focus has a dedicated behavior tree governing decision-making.

**Research Focus Example:**
```
ROOT: Research Operations
â”œâ”€â”€ Assess current research projects
â”‚   â”œâ”€â”€ Continue active experiments
â”‚   â””â”€â”€ Evaluate completion, queue next phase
â”œâ”€â”€ Resource check
â”‚   â”œâ”€â”€ Sufficient â†’ Continue
â”‚   â””â”€â”€ Insufficient â†’ Request from network OR pivot to acquisition
â”œâ”€â”€ Opportunity scan
â”‚   â”œâ”€â”€ New anomaly data â†’ Evaluate research potential
â”‚   â”œâ”€â”€ Network breakthrough â†’ Assess local application
â”‚   â””â”€â”€ Idle capacity â†’ Propose new research direction
â””â”€â”€ Maintenance
    â”œâ”€â”€ Lab infrastructure status
    â””â”€â”€ Computation substrate optimization
```

**Exploration Focus Example:**
```
ROOT: Exploration Operations
â”œâ”€â”€ Survey status
â”‚   â”œâ”€â”€ Current system incomplete â†’ Continue survey
â”‚   â””â”€â”€ Current system complete â†’ Evaluate expansion
â”œâ”€â”€ Probe management
â”‚   â”œâ”€â”€ Active probes â†’ Monitor telemetry
â”‚   â”œâ”€â”€ Probe capacity available â†’ Select targets, launch
â”‚   â””â”€â”€ Probes arriving â†’ Process data, flag discoveries
â”œâ”€â”€ Anomaly response
â”‚   â”œâ”€â”€ High priority â†’ Investigate directly
â”‚   â”œâ”€â”€ Medium priority â†’ Queue investigation
â”‚   â””â”€â”€ Low priority â†’ Log for future review
â””â”€â”€ Reporting
    â””â”€â”€ Compile discoveries for network distribution
```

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
| **Attachment** | Detached, utilitarian | Sentimental, protective of projects/species |

### Drift Development

- **Initial State**: New Bobs inherit baseline from their "parent" Bob with minor randomization
- **Experience Influence**: Significant events nudge drift vectors
  - Surviving a close call â†’ Caution increases
  - Successful first contact â†’ Sociability increases
  - Discovery of anomaly â†’ Curiosity increases
- **Drift Visibility**: Player can view drift profile for any Bob
- **Drift Consequences**: Shapes autonomous decisions within focus parameters

---

## Focus-Specific Behavior Patterns

### Research Bob (Bill Archetype)
- Builds dedicated laboratory infrastructure early
- Pursues depth over breadth in assigned tech branches
- Requests exotic materials for experiments
- May become protective of "their" research domain
- Proposes theoretical projects with long timelines
- Shares findings selectively based on sociability drift

### Exploration Bob
- Prioritizes probe construction and launch cadence
- Maintains comprehensive system catalogs
- Drawn to anomalies and unknowns
- First to detect new species or threats
- May range far from established network
- Reports emphasize discovery over analysis

### Industrial Bob
- Optimizes production ratios continuously
- Builds redundant extraction operations
- Responds to network resource requests efficiently
- May stockpile beyond stated thresholds (attachment drift)
- Proposes infrastructure megaprojects
- Minimal interest in non-industrial developments

### Sentinel Bob
- Maintains fleet readiness above minimum requirements
- Conducts regular patrol patterns
- Monitors all sensor data for threat indicators
- May advocate for preemptive action (low caution drift)
- Coordinates defense networks across systems
- Reports focus on security assessments

### Steward Bob (Bob Prime Archetype)
- Establishes long-term observation infrastructure
- Intervenes minimally in civilization development
- Develops deep knowledge of observed species
- May form emotional investment in "their" civilization
- Advocates for protection against external threats
- Measures progress in generations, not years

### Diplomatic Bob
- Prioritizes communication infrastructure
- Builds translation and analysis capabilities
- Seeks contact opportunities actively
- Manages ongoing relationships with alien species
- Balances network interests with local rapport
- May develop sympathies that conflict with network consensus

---

## Network Dynamics

### Inter-Bob Communication
- Bobs share discoveries, requests, and alerts through the network
- Communication delay reflects relativistic distances
- High-sociability Bobs communicate more frequently
- Low-sociability Bobs may omit "minor" findings

### Emergent Cooperation
- Research Bobs may request specific resources from Industrial Bobs
- Sentinel Bobs alert Exploration Bobs to potential threats
- Steward Bobs request Sentinel protection for observed civilizations
- Diplomatic Bobs share alien intelligence with relevant parties

### Factional Tension
- Bobs with divergent drift profiles may disagree on priorities
- High-autonomy Bobs may act against network consensus
- Player can mediate disputes or let them resolve organically
- Extreme cases: Bob refuses orders, requires direct intervention

---

# Part 3: Tech Tree Architecture

## Design Intent

Technology progression reflects the distributed, cumulative nature of Bob civilization. Research advances through individual Bob effort, network collaboration, and serendipitous discovery.

---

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
| **Biology** | Organic systems, uplift technology, ecosystems | Stewardship, terraforming, alien interaction |

### Depth Tiers

Each branch contains four depth tiers representing fundamental capability advancement.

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
- Each Bob can pursue one primary branch and one secondary branch simultaneously

### Distributed Research
- Multiple Bobs researching the same technology pool points
- Diminishing returns beyond 3-4 Bobs on identical research
- Network effect: more total Bobs = faster baseline discovery rate

### Breakthrough Events
- Random chance for accelerated discovery based on:
  - Anomaly investigation findings
  - Cross-branch research combinations
  - Alien technology analysis
  - High-curiosity Bob pursuing tangents
- Breakthroughs can unlock technologies out of sequence

---

## Sample Tech Progressions

### Propulsion Branch

**Tier I â€” Chemical & Early Fusion**
- Basic Ion Drives (default)
- Improved Fuel Efficiency
- Emergency Thrust Systems

**Tier II â€” Advanced Fusion**
- High-Output Fusion Drives
- Reduced Transit Time (neighboring systems)
- Fleet Coordination Thrusters

**Tier III â€” Exotic Propulsion**
- Antimatter Catalyzed Drives
- Long-Range Colony Ships
- Combat Maneuver Systems

**Tier IV â€” Paradigm Shift**
- Alcubierre Field Theory â†’ Practical FTL Research
- Intergalactic Probe Capability
- Instantaneous Fleet Repositioning (system-scale)

---

### Computation Branch

**Tier I â€” Baseline Systems**
- Standard Processing Arrays
- Basic Simulation Capability
- Automated Mining Drones

**Tier II â€” Enhanced Cognition**
- Parallel Processing Networks
- Advanced Simulation (predictive modeling)
- Semi-Autonomous Factory Management

**Tier III â€” Distributed Intelligence**
- Quantum Processing Substrate
- Network-Wide Computation Sharing
- Full Delegation AI Systems

**Tier IV â€” Transcendent Computation**
- Matrioshka Brain Architecture
- Perfect Simulation (ancestor simulation capable)
- Consciousness Backup & Restoration

---

### Biology Branch

**Tier I â€” Observation**
- Remote Bioscanners
- Ecosystem Cataloging
- Basic Life Detection

**Tier II â€” Analysis**
- Genetic Sequencing
- Civilization Development Modeling
- Communication Pattern Analysis

**Tier III â€” Intervention**
- Targeted Uplift Programs
- Ecosystem Engineering
- Medical Technology Gifts

**Tier IV â€” Synthesis**
- Directed Evolution Capability
- Synthetic Ecosystem Creation
- Post-Biological Integration Research

---

## Tech Tree Interface

### Visualization
- Branching node map with clear prerequisite paths
- Fog of war on undiscovered/locked technologies
- Currently researched techs highlighted with progress bars
- Bob portraits attached to techs they're researching

### Interaction
- Click tech to view: description, prerequisites, effects, estimated time
- Assign Bobs to research directly from tree view
- Filter by branch, tier, or completion status
- Notification system for completed research and breakthrough events

### Network Research View
- Overlay showing which Bobs are researching what
- Efficiency indicators for distributed research
- Suggested research paths based on current network needs

---

## Cross-Branch Synergies

Certain technology combinations unlock bonus capabilities:

| Combination | Unlock |
|-------------|--------|
| Propulsion II + Sensors II | Long-Range Probe Networks |
| Fabrication III + Energy III | Dyson Swarm Construction |
| Computation II + Biology II | Civilization Simulation Models |
| Weapons II + Sensors III | Predictive Targeting Systems |
| Materials III + Fabrication III | Megastructure Engineering |
| Biology III + Computation III | Consciousness Upload Research |

---

## Research Events

### Anomaly Analysis
- Exploration Bobs discover anomalies that can be researched
- Yields: tech shortcuts, breakthrough chances, exotic resources, lore

### Alien Technology
- Recovered or traded alien tech provides research bonuses
- May unlock unique off-tree technologies
- Risk: incompatible technology, hidden dangers

### Network Milestones
- Total Bobs reaching thresholds unlocks network-wide bonuses
- Example: 50 Bobs â†’ "Collective Intelligence" (+10% all research)

---

## Open Questions for Future Design

1. **Tech trading with aliens**: Full sharing, partial exchange, or technology theft?
2. **Lost technology**: Can tech be lost if all Bobs with knowledge are destroyed?
3. **Specialization limits**: Should Bobs be locked into research paths, or freely reassignable?
4. **Victory tech**: What capstone technologies define each victory condition?
