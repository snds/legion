# Bobiverse: Replication Protocol
## Audio Direction â€” Music Systems

---

## Intent-Driven Progressive Music

The music system responds to gameplay state through activity parameters rather than simple location or menu triggers. Inspired by Total Annihilation's pioneering approach, tracks are selected and layered based on what the player is doing and intending, creating seamless emotional continuity across play sessions.

---

## Activity Parameter Categories

### Primary Intent States

| Intent | Trigger Conditions | Musical Character |
|--------|-------------------|-------------------|
| **Contemplation** | Idle observation, map browsing, reviewing data | Sparse, ambient, wide stereo field |
| **Construction** | Active building, factory management, resource allocation | Rhythmic pulse, additive layers, forward momentum |
| **Exploration** | Probe deployment, system scanning, unknown territory | Mysterious motifs, unresolved harmonies, sense of discovery |
| **Coordination** | Multi-Bob management, delegation adjustments, network activity | Interlocking patterns, call-and-response phrases |
| **Tension** | Threat proximity, unknown contact, resource scarcity | Sustained drones, rhythmic uncertainty, minor modality |
| **Combat** | Active engagement, fleet maneuvering, tactical decisions | Full orchestration, driving tempo, brass prominence |
| **Resolution** | Victory state, threat neutralized, milestone achieved | Harmonic resolution, major modality, triumphant brass |
| **Loss** | Bob destruction, system loss, significant setback | Sparse texture, descending lines, unresolved cadence |

### Parameter Blending

Multiple intent states can coexist with weighted influence:

- Construction (60%) + Tension (40%) = Building under threat pressure
- Exploration (70%) + Contemplation (30%) = Leisurely discovery
- Combat (80%) + Coordination (20%) = Multi-front engagement

The music system cross-fades between stems based on parameter weights, allowing nuanced emotional response to complex game states.

---

## Temporal Zoom Integration

Music character shifts with zoom scale, reflecting the cognitive and emotional space of each domain.

### Intimate Scale (1:1 Time)

**Character**: Personal, immediate, detailed

- Solo instruments or small ensembles
- Close, dry acoustic space
- Reactive to micro-events (resource collection, component placement)
- Tempo tied to player action rhythm

**Instrumentation**: Piano, solo strings, close-mic percussion, synthesizer pads

### Local Scale (Hours â†’ Minutes)

**Character**: Purposeful, industrious, expanding

- Chamber ensemble textures
- Medium reverb suggesting operational space
- Rhythmic foundation supporting construction flow
- Melodic fragments that develop with progress

**Instrumentation**: String quartet, woodwind solos over pad, tuned percussion, subtle electronics

### System Scale (Days â†’ Minutes)

**Character**: Strategic, interconnected, orchestral

- Full orchestral palette available
- Concert hall acoustic space
- Themes representing different Bob focuses interweaving
- Tempo reflects system-wide activity density

**Instrumentation**: Full orchestra with brass prominence, piano doubling melodic lines, orchestral percussion

### Galactic Scale (Months â†’ Seconds)

**Character**: Vast, contemplative, timeless

- Sparse textures despite available density
- Cathedral/cosmic reverb
- Long melodic arcs spanning compressed time
- Harmonic motion measured in geological terms

**Instrumentation**: Sustained strings, distant brass, choir elements, deep synthesis, sparse piano

---

## Compositional Techniques

Drawing from Jeremy Soule's Total Annihilation approach:

### Doubling for Color

Piano or xylophone doubles brass melodic lines, adding brightness and definition without increasing weight. This technique keeps textures agile and allows rapid scaling between intensity levels.

### Tempo Flexibility

Compositions built with tempo-variable sections. A piece can begin at contemplative pace and seamlessly accelerate as activity intensifiesâ€”achieved through:

- Stems recorded at multiple tempos with aligned phrase boundaries
- Rhythmic elements that function across tempo ranges
- Melodic material that retains character at different speeds

### Modular Phrase Structure

Musical phrases designed as interlocking modules:

- 4-bar, 8-bar, and 16-bar units that combine freely
- Transition phrases that bridge between intensity levels
- Bookend phrases for entering/exiting activity states

### Harmonic Suspension

Extended sections of harmonic ambiguity allow flexible emotional coloring based on what resolves them. A sustained passage can resolve to triumph or tragedy depending on game outcome.

---

## Activity-Based Track Selection

### Track Categories

Following Total Annihilation's model, adapted for zoom-scale complexity:

| Category | Zoom Affinity | Activity Trigger |
|----------|---------------|------------------|
| **Ambient** | All scales | Low activity, observation, planning |
| **Build** | Intimate, Local | Construction activity above threshold |
| **Survey** | Local, System | Exploration, scanning, probe deployment |
| **Network** | System, Galactic | Multi-Bob coordination, delegation |
| **Alert** | All scales | Threat detection, unknown contact |
| **Battle** | Intimate, Local, System | Active combat engagement |
| **Aftermath** | All scales | Post-combat, victory or defeat resolution |

### Selection Logic

```
Track Priority = (Activity Intensity Ã— Category Weight) + Zoom Modifier + Recency Penalty

Where:
- Activity Intensity: 0.0â€“1.0 based on parameter values
- Category Weight: Designer-tuned per category
- Zoom Modifier: Scale-appropriate tracks receive bonus
- Recency Penalty: Recently-played tracks deprioritized
```

### Transition Handling

- **Soft transitions**: Cross-fade over 2â€“4 bars when activity shift is gradual
- **Hard transitions**: Immediate cut to new material on sudden state change (combat initiation, Bob destruction)
- **Bridge passages**: Dedicated transition material for anticipated state changes (approaching combat, completing major construction)

---

## Implementation Framework

### Stem Architecture

Each track decomposed into stems for dynamic mixing:

| Stem Layer | Purpose | Dynamic Control |
|------------|---------|-----------------|
| **Foundation** | Harmonic bed, always present | Volume only |
| **Rhythm** | Pulse and momentum | Volume, filter |
| **Melody** | Primary thematic material | Volume, pan, filter |
| **Color** | Doublings, embellishments | Volume, presence based on intensity |
| **Accent** | Reactive hits, stingers | Triggered by events |

### Parameter-to-Mix Mapping

Activity parameters directly control stem presence:

- Construction intensity â†’ Rhythm stem volume
- Threat proximity â†’ Foundation filter (darker = closer threat)
- Coordination complexity â†’ Melody stem layering (more Bobs = more voices)
- Combat intensity â†’ Full stem engagement + tempo acceleration

### Event Stingers

Short musical phrases triggered by discrete events:

| Event | Stinger Character |
|-------|-------------------|
| Bob replication complete | Ascending arpeggio, triumphant |
| New system discovered | Mystery motif, open fifth |
| Threat detected | Low brass punctuation, tension |
| Bob destruction | Descending line, unresolved |
| Tech breakthrough | Bright chord, forward resolution |
| First contact | Alien texture, ambiguous tonality |
| The Others detected | Distinctive threat motif, dread |

---

## Emotional Mapping by Game Phase

### Early Game (Single Bob)

**Dominant emotions**: Wonder, vulnerability, potential

- Sparse instrumentation reflecting isolation
- Open harmonies suggesting possibility
- Personal, intimate acoustic space
- Contemplation and exploration states predominant

### Mid Game (Growing Network)

**Dominant emotions**: Competence, expansion, complexity

- Fuller textures as network grows
- Interlocking themes representing Bob diversity
- Coordination and construction states gain prominence
- First tension states as threats emerge

### Late Game (Galactic Presence)

**Dominant emotions**: Power, responsibility, existential stakes

- Full orchestral capability deployed
- Themes from early game return transformed
- All activity states in regular rotation
- Weight of scale reflected in harmonic gravity

### The Others Confrontation

**Dominant emotions**: Dread, determination, finality

- Distinctive harmonic language for Others (dissonance, alien intervals)
- Music reflects inevitability of confrontation
- Resolution states carry greater weight
- Victory theme incorporates survival/triumph synthesis

---

## Open Questions for Audio Lead

1. **Leitmotif system**: Should individual Bobs or Bob lineages develop recognizable themes that evolve with personality drift?

2. **Silence as tool**: How much deliberate silence should punctuate the score, particularly at galactic scale?

3. **Diegetic integration**: Should certain music elements be positioned as "Bob is playing this" versus pure score?

4. **Cultural music**: If stewardship systems are added later, how should alien species' musical traditions manifest?

5. **Player customization**: Allow players to influence musical tone/instrumentation preferences?
