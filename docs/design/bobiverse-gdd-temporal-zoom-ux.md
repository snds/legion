# Bobiverse: Replication Protocol
## GDD Expansion â€” Temporal Zoom UX System

---

## Design Intent

The Temporal Zoom system unifies camera perspective, time flow, and interaction granularity into a single continuous input. Drawing from the strategic zoom of Supreme Commander, the economic layering of Anno, and the time control of Stellaris, the system creates distinct gameplay textures at each scale while maintaining seamless transitions.

**Core Innovation**: Zoom level directly governs time compression. Close engagement means real-time precision; distant oversight means relativistic planning.

---

## Reference Analysis

| Game | Zoom Contribution | Time Contribution | Adopted Element |
|------|-------------------|-------------------|-----------------|
| **Supreme Commander** | Seamless strategic zoom, unit iconography at distance | Real-time with speed controls | Icon abstraction system, continuous zoom |
| **Anno** | Building-level to island-level economic views | Real-time, speed adjustable | Production overlay density by zoom |
| **Factorio/Satisfactory** | First-person to factory overview | Real-time with pause | Direct avatar control at intimate scale |
| **Sins of a Solar Empire** | Ship to empire scale | Real-time, phase-based pacing | Fleet behavior visualization |
| **Stellaris** | Planet to galaxy, multiple map modes | Adjustable speed, heavy pause use | Galaxy-scale time compression |
| **Civilization** | Unit to world, strategic overlays | Turn-based abstraction | Decision batching at high zoom |

---

## The Four Zoom Domains

The continuous zoom range divides into four functional domains, each with distinct interaction models.

---

### Domain 1: Intimate Scale

**Perspective**: First-person cockpit / third-person avatar  
**Time Flow**: Real-time (1:1)  
**Camera**: Free look, orbit around Bob or controlled unit

#### When Players Enter This Scale
- Direct combat engagement
- Anomaly investigation requiring physical presence
- Precision construction or repair tasks
- First contact scenarios
- Tutorial sequences

#### Interaction Model
- Direct movement controls (WASD or controller)
- Targeting reticle for weapons/tools
- Interaction prompts for objects and interfaces
- HUD elements: health/shields, ammunition, local sensors

#### Visual Treatment
- Full environmental detail rendering
- Particle effects, lighting, material fidelity
- Other Bobs/units appear as physical entities
- UI minimized to essential combat/interaction HUD

#### Transition Trigger
- Scroll wheel / pinch gesture begins pull-back
- Dedicated "exit to local" hotkey
- Mission completion auto-transitions to Local scale

#### Inspiration Notes
- Factorio's character movement within the factory
- Satisfactory's first-person construction
- Space combat sims (Freespace, X4) for cockpit feel

---

### Domain 2: Local Scale

**Perspective**: Orbital / system view  
**Time Flow**: Accelerated (1 second = minutes to hours, adjustable)  
**Camera**: Free orbit around system center, zoom within domain

#### When Players Spend Time Here
- Factory layout and construction
- Station and habitat design
- Local fleet coordination
- Resource extraction management
- Intra-system logistics

#### Interaction Model
- Click-to-select objects, structures, fleets
- Drag-to-place construction blueprints
- Production chain visualization overlays
- Context menus for detailed configuration

#### Visual Treatment
- Structures rendered with moderate detail
- Ships as distinct 3D models with faction markings
- Resource flows shown as animated lines/particles
- Planet/moon surfaces visible, atmospheric effects

#### UI Elements at This Scale
- Production sidebar (Factorio-style)
- Local resource tallies
- Construction queue
- Fleet roster panel
- Alert notifications from this system

#### Time Control
- Speed slider: 1x (near real-time) to 100x (hours per second)
- Pause button always available
- Auto-pause on: combat initiation, significant event, player preference triggers

#### Transition Behavior
- **Zoom in** â†’ Intimate: Centers on selected Bob/unit, transitions to cockpit/avatar
- **Zoom out** â†’ Regional: System becomes a node, neighboring systems appear

#### Inspiration Notes
- Anno's island-level production management
- Dyson Sphere Program's orbital construction view
- Homeworld's tactical fleet control

---

### Domain 3: Regional Scale

**Perspective**: Star cluster / local space map  
**Time Flow**: Compressed (1 second = days to weeks)  
**Camera**: Pan across cluster, zoom within domain

#### When Players Spend Time Here
- Multi-system logistics coordination
- Colony oversight across nearby systems
- Trade route establishment
- Regional threat assessment
- Probe and fleet transit monitoring

#### Interaction Model
- Systems as interactive nodes (click to expand info panel)
- Drag to create transit orders between systems
- Multi-select for fleet grouping
- Overlay toggles: resource flow, threat level, research activity

#### Visual Treatment
- Star systems as stylized icons with status indicators
- Transit lines showing fleet/probe movement
- Relative scale preserved (nearby systems larger)
- Background: nebulae, stellar phenomena, soft lighting

#### System Node Information
Each system node displays at-a-glance status:
- Bob count and primary focus color
- Resource production summary (icons)
- Alert indicator (green/yellow/red)
- Transit traffic (incoming/outgoing)

#### UI Elements at This Scale
- Regional resource summary
- Active transit list
- System comparison panel
- Network research progress
- Diplomatic status with contacted species

#### Time Control
- Speed slider: 10x to 1000x (days to weeks per second)
- Pause available
- Auto-pause on: fleet arrival, first contact, threat detection, player triggers

#### Transition Behavior
- **Zoom in** â†’ Local: Selected system expands to orbital view
- **Zoom out** â†’ Galactic: Cluster becomes region marker, full galaxy appears

#### Inspiration Notes
- Stellaris sector management
- Sins of a Solar Empire gravity well transitions
- Endless Space system-to-constellation flow

---

### Domain 4: Galactic Scale

**Perspective**: Full star map  
**Time Flow**: Highly compressed (1 second = months to years)  
**Camera**: Pan across galaxy, zoom within domain

#### When Players Spend Time Here
- Long-term strategic planning
- Civilizational arc decisions
- Relativistic fleet deployment
- Threat assessment at species scale
- Victory condition tracking

#### Interaction Model
- Regions and systems as data points
- Overlay modes: political, resource, threat, research, expansion
- Selection shows aggregate statistics
- Orders issued here are high-level directives

#### Visual Treatment
- Abstract star map with density clouds
- Owned/known/unknown space color-coded
- Species territories as colored boundaries
- Major events marked with iconography

#### Information Density
At this scale, individual Bobs are abstracted:
- Systems show Bob count as number, not individuals
- Fleet strength as aggregate values
- Production as net flow rates
- Research as branch progress bars

#### UI Elements at This Scale
- Galactic resource dashboard
- Victory condition progress
- Species relationship summary
- Timeline of major events (scrollable history)
- Strategic alerts panel

#### Time Control
- Speed slider: 100x to 10000x (months to years per second)
- Pause essential for planning
- Auto-pause on: major threat emergence, victory condition met, significant species event

#### Transition Behavior
- **Zoom in** â†’ Regional: Selected region expands to cluster view
- No further zoom out; galactic is maximum scale

#### Inspiration Notes
- Civilization's strategic map view
- Stellaris galaxy map
- 4X genre strategic overlays

---

## Time-Zoom Coupling

### The Core Relationship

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
- **Maximum**: 10x domain default (for waiting through transit, etc.)

### Pause Behavior

Pause works identically at all scales:
- Spacebar toggles pause
- All simulation stops
- Full interaction remains available (orders, construction, UI)
- "Step forward" option advances fixed time increment

### Auto-Pause Triggers

Configurable events that automatically pause:
- Combat initiated (any scale)
- Bob destroyed or critically damaged
- New species contact
- Research completed
- Construction completed (optional)
- Fleet arrival at destination (optional)
- Threat level change (optional)
- Civilization milestone (Steward focus)

---

## Seamless Transition Design

### Zoom Animation

Transitions between domains use continuous animation:
1. Camera position interpolates smoothly
2. Time compression adjusts gradually (not instant)
3. Detail level fades: objects transition to icons to markers
4. UI panels slide in/out based on relevance

### Supreme Commander Iconography

At distance, objects become **strategic icons**:

| Object Type | Local View | Regional View | Galactic View |
|-------------|------------|---------------|---------------|
| Bob | Detailed ship model | Ship silhouette + name | Count number |
| Fleet | Individual ships | Formation icon + strength | Aggregate arrow |
| Station | 3D structure | Simplified icon + type | Dot on system |
| System | N/A (inside it) | Star + status ring | Density point |
| Civilization | Planet detail | System marker | Territory color |

### Context Preservation

When zooming out and back in:
- Last selected object remains selected
- Camera returns to same relative position
- UI panel states preserved
- Active orders continue

---

## Multi-Domain Awareness

### Picture-in-Picture

Players can pin a secondary view:
- Small viewport showing different zoom domain
- Example: Galactic overview while managing Local factory
- Click PiP to swap views
- Alerts from any domain visible regardless of current view

### Alert System

Alerts classified by urgency and domain:
- **Critical** (red): Combat, Bob danger, existential threat â†’ Forces attention
- **Important** (yellow): Completion, arrival, contact â†’ Notification + sound
- **Informational** (blue): Progress, minor events â†’ Log entry only

Alert interaction:
- Click alert â†’ Camera transitions to relevant scale and location
- Dismiss alert â†’ Removed from queue
- Alert log â†’ Scrollable history accessible at any scale

### Split Attention Mechanics

The game acknowledges players cannot watch everything:
- Delegated Bobs operate autonomously (see Delegation System)
- Events at unobserved scales continue
- Player choices about where to focus attention carry consequences
- The game does not punish players for not being omniscient

---

## Control Schemes

### Mouse + Keyboard (Primary)

| Input | Function |
|-------|----------|
| Scroll wheel | Zoom in/out (continuous) |
| Middle mouse drag | Pan camera |
| Right mouse drag | Orbit camera (Local/Intimate) |
| Left click | Select |
| Left drag | Box select / placement |
| Spacebar | Pause toggle |
| Tab | Cycle through owned Bobs |
| Hotkeys 1-4 | Jump to zoom domain |
| F1-F8 | Overlay toggles |

### Controller Support

| Input | Function |
|-------|----------|
| Right stick | Camera control |
| Left stick | Pan (high zoom) / Movement (Intimate) |
| Triggers | Zoom in/out |
| Bumpers | Cycle selection |
| A/X | Select / Confirm |
| B/O | Back / Cancel |
| Start | Pause |
| D-pad | Quick overlay toggles |

### Touch (Tablet/Mobile)

| Gesture | Function |
|---------|----------|
| Pinch | Zoom in/out |
| Two-finger drag | Pan camera |
| Tap | Select |
| Long press | Context menu |
| Swipe from edge | UI panel access |

---

## Domain-Specific UI Panels

### Panel Behavior

UI panels appear/disappear based on relevance:
- Production panel: Local only
- Fleet roster: Local + Regional
- Diplomatic status: Regional + Galactic
- Research tree: All scales (collapsed at Intimate)
- Resource summary: Scales with zoom (local â†’ regional â†’ galactic totals)

### Panel Docking

- Panels dock to screen edges
- Players can pin, collapse, or dismiss panels
- Layout saves per zoom domain
- Draggable within constraints

---

## Edge Cases & Special Handling

### Combat Interruption

If combat initiates while at Galactic scale:
1. Alert appears with "Jump to Combat" option
2. If accepted: Smooth zoom to Local or Intimate scale
3. If declined: Combat resolves via delegation AI
4. Post-combat summary available

### Multi-System Combat

Simultaneous combat in multiple systems:
- Player can only directly control one engagement
- Other combats run via AI delegation
- PiP option to monitor secondary engagement
- Post-combat review for all engagements

### Relativistic Messaging

At Galactic scale, communication delay becomes visible:
- Messages from distant Bobs show timestamp and delay
- Orders to distant systems show estimated arrival
- This reinforces the time-scale being represented

### Construction at Speed

Factory building at high time compression:
- Construction completes rapidly (visually fast-forwarded)
- If player wants detailed placement, they zoom in (time slows)
- Pre-designed blueprints allow construction at any scale

---

## Visual Atmosphere by Scale

| Scale | Lighting | Audio | Overall Feel |
|-------|----------|-------|--------------|
| **Intimate** | Dynamic, local sources | Ambient ship sounds, alerts, combat audio | Tense, immediate |
| **Local** | Stellar lighting, shadows | Soft industrial hum, notification chimes | Productive, focused |
| **Regional** | Stylized glow, soft edges | Ambient space, distant activity | Contemplative, managerial |
| **Galactic** | Abstract, data-visualization | Minimal ambient, strategic stings | Grand, historical |

---

## Open Design Questions

1. **Zoom friction**: Should there be any resistance or cost to rapid scale-shifting, or fully fluid?
2. **Simultaneous players**: In multiplayer, do all players share a time scale, or independent?
3. **VR support**: Intimate scale is natural for VRâ€”how do higher scales translate?
4. **Accessibility**: How to support players who find rapid zooming disorienting?
