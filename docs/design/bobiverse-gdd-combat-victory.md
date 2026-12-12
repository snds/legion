# Bobiverse: Replication Protocol
## GDD Expansion â€” Combat Systems & Victory Conditions

---

# Part 1: Combat Design

## Design Intent

Combat is consequential but not constant. The threat of conflict shapes strategic decisions; actual engagements are high-stakes moments that reward preparation and tactical skill. Bob survivability is paramountâ€”losing a Bob means losing accumulated personality, relationships, and specialization.

**Core Tension**: Bobs are irreplaceable individuals piloting replaceable hardware. Players must balance risk tolerance against strategic necessity.

---

## Combat Scale Integration

Combat occurs across all temporal zoom domains with different interaction models.

| Scale | Combat Type | Player Role | Time Flow |
|-------|-------------|-------------|-----------|
| **Intimate** | Direct piloting | Fly ship, aim weapons, manage systems | Real-time |
| **Local** | Tactical fleet | Issue orders, position groups, target priority | Real-time with pause |
| **Regional** | Operational | Coordinate multi-system response, reinforce | Compressed, auto-pause on contact |
| **Galactic** | Strategic | Allocate forces, set doctrine, long-term positioning | Highly compressed, event-driven |

---

## Fleet Composition

### Ship Classes

| Class | Role | Crew | Survivability | Cost |
|-------|------|------|---------------|------|
| **Probe** | Reconnaissance, early warning | None (autonomous) | Expendable | Very low |
| **Drone** | Swarm combat, point defense | None (autonomous) | Expendable | Low |
| **Fighter** | Direct combat, interception | Bob or autonomous | Low | Moderate |
| **Corvette** | Patrol, escort, fast response | Bob | Moderate | Moderate |
| **Frigate** | Multi-role combat, system defense | Bob | Good | High |
| **Destroyer** | Heavy combat, fleet anchor | Bob | High | Very high |
| **Carrier** | Drone/fighter deployment, command | Bob | High | Very high |
| **Capital Ship** | Fleet command, heavy assault | Bob + drone complement | Very high | Extreme |

### Autonomous vs. Bob-Crewed

**Autonomous Vessels (Drones, Probes, some Fighters):**
- Expendable by design
- Limited tactical flexibility
- Controlled by nearest Bob or standing orders
- Effective in swarms
- No consciousness loss on destruction

**Bob-Crewed Vessels:**
- Full tactical capability
- Personality and experience at risk
- Can retreat, improvise, adapt
- Command presence for autonomous units
- Destruction = Bob death (unless backup exists)

---

## Ship Design System

Players design ships using modular components unlocked through the tech tree.

### Hull Framework

Each ship class has a hull with:
- **Hardpoints**: Weapon mount locations
- **Module slots**: System installation capacity
- **Armor rating**: Base damage resistance
- **Maneuver profile**: Speed, acceleration, agility
- **Signature**: Detection visibility

### Component Categories

| Category | Examples | Tradeoffs |
|----------|----------|-----------|
| **Weapons** | Railguns, lasers, missiles, point defense | Damage vs. range vs. fire rate |
| **Defense** | Armor plating, shields, ECM, decoys | Protection vs. mass vs. power |
| **Propulsion** | Fusion drives, ion engines, emergency thrust | Speed vs. fuel vs. signature |
| **Sensors** | Radar, lidar, passive arrays, targeting | Range vs. precision vs. power |
| **Command** | Drone control, fleet coordination, comms | Capacity vs. complexity |
| **Special** | Cloaking, boarding systems, self-destruct | Unique capabilities |

### Design Validation

Ship designs must balance:
- Power budget (generation vs. consumption)
- Mass budget (thrust vs. total weight)
- Heat budget (generation vs. dissipation)
- Volume constraints (components must fit)

Invalid designs flagged before construction.

---

## Combat Mechanics

### Detection and Engagement Range

Combat begins with detection:

| Phase | Description | Player Options |
|-------|-------------|----------------|
| **Unaware** | No knowledge of enemy presence | N/A |
| **Suspected** | Anomalous readings, possible contact | Investigate, ignore, prepare |
| **Detected** | Confirmed contact, limited data | Close to identify, retreat, shadow |
| **Identified** | Full sensor picture | Engage, negotiate, evade |
| **Engaged** | Active combat | Fight, flee, surrender |

**Detection Factors:**
- Sensor capability vs. target signature
- Distance and intervening obstacles
- Active emissions vs. passive observation
- ECM and stealth systems

### Weapon Systems

| Type | Characteristics | Best Against |
|------|-----------------|--------------|
| **Kinetic (Railgun)** | High damage, travel time, limited ammo | Large slow targets |
| **Energy (Laser)** | Instant hit, power-hungry, reduced by armor | Small fast targets |
| **Missile** | Tracking, counterable, high alpha damage | All targets, if not intercepted |
| **Point Defense** | Short range, rapid fire, defensive | Missiles, drones, fighters |
| **Area Effect** | Damage over volume, friendly fire risk | Swarms, close formations |

### Damage and Destruction

**Ship Damage Model:**
- Component damage (weapons disabled, drives damaged)
- Hull integrity (structural failure threshold)
- Crew systems (life support, consciousness housing)

**Destruction Outcomes:**

| Outcome | Condition | Consequence |
|---------|-----------|-------------|
| **Disabled** | Systems offline, hull intact | Salvageable, crew survives |
| **Destroyed** | Hull breach, systems lost | Crew at risk, possible escape |
| **Annihilated** | Complete destruction | No recovery possible |

---

## Bob Survivability

### Consciousness Preservation

Bob death is the permanent loss of an individual. Mitigation options:

| Method | Requirement | Limitation |
|--------|-------------|------------|
| **Escape pod** | Ship equipped, time to launch | Must reach friendly space |
| **Emergency backup** | Recent backup stored elsewhere | Backup may be outdated |
| **Consciousness transfer** | Nearby friendly ship, transfer tech | Range-limited, vulnerable during |
| **Distributed consciousness** | Late-game tech | Experimental, identity questions |

### Risk Tolerance Settings

Players set per-Bob risk tolerance:

| Setting | Behavior |
|---------|----------|
| **Cautious** | Retreats early, avoids fair fights, prioritizes survival |
| **Balanced** | Standard engagement, withdraws when outmatched |
| **Aggressive** | Presses attacks, accepts higher risk for objectives |
| **Reckless** | Fights to destruction, last resort or desperation |

Delegation AI respects these settings for autonomous combat.

---

## Direct Combat (Intimate Scale)

When a player zooms to intimate scale during combat:

### Control Model

- **Flight**: Direct ship movement (WASD/stick)
- **Targeting**: Aim reticle for manual weapons
- **Systems**: Hotkey access to shields, ECM, special systems
- **Tactical**: Quick commands to wingmates/drones

### HUD Elements

- Ship status (hull, shields, heat, ammo)
- Target information (range, bearing, health)
- Threat indicators (incoming missiles, targeting locks)
- Wingmate/drone status
- Tactical minimap

### Skill Expression

Direct combat rewards:
- Maneuvering (using terrain, managing angles)
- Timing (shield cycling, weapon cooldowns)
- Target prioritization
- Resource management (ammo, power, heat)
- Situational awareness

---

## Tactical Combat (Local Scale)

Fleet-level combat at local zoom:

### Control Model

- **Selection**: Click/box select ship groups
- **Orders**: Right-click for movement, attack, special actions
- **Formations**: Preset formation assignments
- **Focus fire**: Priority target designation
- **Retreat**: Withdrawal orders with rally points

### Tactical Orders

| Order | Effect |
|-------|--------|
| **Attack** | Engage designated target |
| **Defend** | Protect designated asset |
| **Hold position** | Maintain location, engage in range |
| **Patrol** | Cycle through waypoints, engage contacts |
| **Retreat** | Withdraw to rally point |
| **Scatter** | Break formation, evade |
| **Ram** | Suicide attack (drones/desperate) |

### Fleet Coordination

- **Command ships** extend order range and responsiveness
- **Communication delay** at extreme range
- **Morale effects** from losses, victories, leadership
- **Formation bonuses** for maintained cohesion

---

## Operational Combat (Regional Scale)

Multi-system conflict management:

### Control Model

- Systems as nodes with fleet icons
- Reinforcement routing between systems
- Theater-wide priority setting
- Reserve allocation

### Operational Decisions

| Decision | Scope |
|----------|-------|
| **Reinforce** | Send fleets to threatened systems |
| **Withdraw** | Abandon indefensible positions |
| **Counterattack** | Strike enemy-held systems |
| **Raid** | Hit-and-run on enemy logistics |
| **Fortify** | Dig in at key positions |

### Delegation at This Scale

Combat in individual systems resolved by:
- Sentinel Bobs with appropriate autonomy
- Standing engagement orders
- Fleet behavior presets
- Player can zoom in to take direct control

---

## Strategic Combat (Galactic Scale)

War across the network:

### Control Model

- Regions as strategic blocks
- Force allocation percentages
- Production priority to military
- Alliance coordination

### Strategic Decisions

| Decision | Scope |
|----------|-------|
| **Total mobilization** | Network-wide war footing |
| **Strategic retreat** | Consolidate to defensible core |
| **Distributed defense** | Spread forces, delay enemy |
| **Concentrated strike** | Mass forces for decisive blow |
| **Attrition strategy** | Trade space for time, wear enemy down |

---

## Defensive Infrastructure

### Static Defenses

| Structure | Location | Function |
|-----------|----------|----------|
| **Sensor platform** | Orbital/Lagrange | Early warning, targeting data |
| **Weapons platform** | Orbital/Lagrange | Fixed firepower |
| **Minefield** | Approach vectors | Area denial |
| **Fortress station** | Strategic points | Hardened defense node |
| **Planetary defense grid** | Surface | Protect surface assets |
| **Shield generator** | Surface/orbital | Area protection |

### Defense Networks

Linked defenses provide:
- Overlapping sensor coverage
- Coordinated fire solutions
- Redundant command paths
- Mutually supporting positions

---

## Combat vs. The Others

The Others require special tactical consideration:

### Others Characteristics

| Trait | Implication |
|-------|-------------|
| **No negotiation** | Combat is only option |
| **Superior numbers** | Cannot win by attrition |
| **Predictable tactics** | Can be exploited |
| **System stripping** | Must prevent establishment |
| **Bob targeting** | Prioritize consciousness preservation |

### Anti-Others Doctrine

**Early Contact:**
- Delay and withdraw
- Gather intelligence
- Alert network
- Do not engage unless necessary

**Prepared Defense:**
- Concentrated fleet at chokepoints
- Defense in depth
- Exploit behavioral patterns
- Preserve Bobs over territory

**Counteroffensive:**
- Strike production/logistics
- Overwhelming local force
- Rapid redeployment
- Coordinate across regions

---

# Part 2: Victory Conditions

## Design Intent

Victory conditions provide direction without mandating playstyle. Multiple paths reward different approachesâ€”expansion, technology, survival, diplomacy. Sandbox mode removes victory pressure for open-ended play.

---

## Victory Types

### Expansion Victory

**Condition**: Establish Bob presence in a threshold number of star systems.

| Difficulty | Systems Required |
|------------|------------------|
| Standard | 50 systems |
| Extended | 100 systems |
| Galactic | 200 systems |

**Tracking:**
- Galaxy map shows claimed vs. unclaimed systems
- Progress percentage displayed
- Milestone notifications (25%, 50%, 75%)

**What Counts:**
- At least one Bob present
- Basic infrastructure established
- System surveyed and cataloged

**Playstyle Rewarded:**
- Exploration focus
- Rapid replication
- Efficient logistics
- Avoiding prolonged conflicts

---

### Technological Victory

**Condition**: Complete a transcendent technology branch, achieving paradigm-shifting capability.

**Victory Technologies (choose one):**

| Technology | Branch Culmination | Narrative |
|------------|-------------------|-----------|
| **Practical FTL** | Propulsion IV | Break the light barrier |
| **Perfect Simulation** | Computation IV | Simulate universe-scale complexity |
| **Matrioshka Brain** | Energy IV + Computation IV | Stellar-scale consciousness |
| **Intergalactic Launch** | Propulsion IV + Materials IV | Reach another galaxy |

**Tracking:**
- Tech tree shows progress toward victory techs
- Prerequisite chains visible
- Research points accumulated

**What's Required:**
- Complete all prerequisites
- Massive resource investment
- Network-wide research coordination
- Time (years of game-time)

**Playstyle Rewarded:**
- Research focus
- Industrial capacity for science
- Distributed Bob network for parallel research
- Long-term planning

---

### Survival Victory

**Condition**: Eliminate or neutralize all existential threats to the Bob network.

**Threat Thresholds:**

| Threat Type | Neutralization Condition |
|-------------|-------------------------|
| **The Others** | Destroyed, contained, or driven from galaxy |
| **Hostile T4+ Species** | Defeated, treaty-bound, or eliminated |
| **Rogue Bob Faction** | Reintegrated, destroyed, or permanently isolated |

**Tracking:**
- Threat assessment panel shows active existential threats
- Progress toward neutralization
- Threat level trend indicators

**What's Required:**
- Military capability
- Strategic coordination
- Intelligence gathering
- Decisive action

**Playstyle Rewarded:**
- Sentinel focus
- Fleet construction
- Strategic positioning
- Aggressive threat response

---

### Diplomatic Victory

**Condition**: Form a galactic federation or alliance encompassing the majority of known space.

**Requirements:**
- Alliance treaties with species controlling 60%+ of inhabited systems
- Alliance stability maintained for 10 game-years
- No active wars between federation members

**Tracking:**
- Diplomatic map shows alliance membership
- Federation stability meter
- Member relationship status

**What's Required:**
- Extensive diplomatic infrastructure
- Trust-building over time
- Conflict resolution
- Mutual threat management

**Playstyle Rewarded:**
- Diplomatic focus
- Cautious expansion
- Trust maintenance
- Coalition building

---

### Economic Victory

**Condition**: Achieve economic dominance through production capacity and trade networks.

**Requirements:**
- Control 40% of galactic resource production
- Active trade agreements with 75% of contacted species
- Complete megastructure network (3+ megastructures operational)

**Tracking:**
- Economic overlay shows production share
- Trade network visualization
- Megastructure progress

**What's Required:**
- Industrial focus
- Efficient logistics
- Trade diplomacy
- Long-term investment

**Playstyle Rewarded:**
- Factory optimization
- Production expansion
- Trade relationships
- Infrastructure building

---

## Victory Configuration

### Game Setup Options

| Option | Choices |
|--------|---------|
| **Victory types enabled** | Any combination, or all |
| **Victory thresholds** | Standard, Extended, Custom |
| **Time limit** | None, or fixed game-years |
| **Sandbox mode** | Disable all victory conditions |

### Difficulty Modifiers

Victory thresholds scale with difficulty:
- **Easy**: 75% of standard thresholds
- **Standard**: Base thresholds
- **Hard**: 125% of standard thresholds
- **Extreme**: 150% of standard thresholds

---

## Victory Progression UI

### Victory Panel

Accessible at all zoom scales:
- List of enabled victory conditions
- Progress bar for each
- Estimated time to completion (based on current rates)
- Bottleneck identification
- Suggested next steps

### Milestone System

Progress milestones provide intermediate goals:

| Milestone | Reward |
|-----------|--------|
| 25% progress | Minor resource bonus |
| 50% progress | Unique technology unlock |
| 75% progress | Significant production boost |
| 100% | Victory achieved |

### Near-Victory Tension

As any player (or AI faction) approaches victory:
- Network-wide alert
- Other factions may ally against leader
- Increased event frequency
- Final push decision point

---

## Sandbox Mode

### Philosophy

Some players want the systems without the pressure. Sandbox mode provides:
- All mechanics functional
- No victory conditions tracked
- No "game over" state
- Perpetual play until player chooses to end

### Sandbox-Specific Features

| Feature | Description |
|---------|-------------|
| **Scenario editor** | Custom starting conditions |
| **Spawn controls** | Add/remove species, threats |
| **Resource multipliers** | Adjust economy speed |
| **Threat toggles** | Enable/disable The Others, etc. |
| **Time controls** | Additional speed options |

---

## Defeat Conditions

### Network Collapse

**Condition**: All Bob instances destroyed.

**Prevention:**
- Maintain distributed network
- Backup consciousness when possible
- Avoid single points of failure
- Strategic retreat when necessary

### Subjugation

**Condition**: Majority of Bob network under hostile control (captured, not destroyed).

**Prevention:**
- Self-destruct protocols
- Resistance networks
- Liberation campaigns
- Diplomatic extraction

### Post-Defeat Options

| Option | Description |
|--------|-------------|
| **Reload save** | Return to earlier state |
| **Continue as remnant** | Play surviving Bobs if any |
| **Start new game** | Fresh beginning |
| **Review timeline** | Examine what went wrong |

---

## Endgame Pacing

### Late-Game Considerations

As games extend:
- Research slows (diminishing returns)
- Threats escalate (Others approach, rivals grow)
- Megaprojects become focus
- Network management complexity increases
- Victory conditions crystallize

### Anti-Stalemate Mechanics

If no progress toward any victory for extended period:
- Crisis events trigger (new threat emergence)
- Resource scarcity events
- Faction instability
- Forced decision points

---

## Victory Cinematics

### Victory Moment

Upon achieving any victory:
- Gameplay pauses
- Cinematic sequence appropriate to victory type
- Statistics summary
- Timeline review
- Options: continue playing, new game, quit

### Statistics Tracked

| Category | Metrics |
|----------|---------|
| **Expansion** | Systems claimed, max simultaneous, Bobs created |
| **Military** | Battles fought, ships destroyed, Bobs lost |
| **Economic** | Resources extracted, facilities built, trade volume |
| **Diplomatic** | Species contacted, treaties signed, alliances formed |
| **Research** | Technologies unlocked, breakthroughs achieved |
| **Time** | Game-years elapsed, real-time played |

---

## Open Design Questions

1. **Competitive scoring**: Should there be a point-based scoring system for comparing runs?
2. **Achievement system**: Unlock cosmetics or bonuses for specific accomplishments?
3. **Legacy mechanics**: Do completed games affect future playthroughs?
4. **Asymmetric victory**: In multiplayer, can different players pursue different victory types simultaneously?
5. **Partial victory**: Recognition for near-victories or significant milestones without full completion?
