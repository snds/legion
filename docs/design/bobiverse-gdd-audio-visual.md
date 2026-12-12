# Bobiverse: Replication Protocol
## GDD Expansion â€” Audio/Visual Direction

---

## Design Intent

The visual and audio design serves a singular emotional thesis: **space is vast, lonely, and beautifulâ€”and you are very small within it.** Every design decision reinforces this feeling while ensuring gameplay remains readable and responsive. The UI exists only when needed, the music breathes with player action, and scale is never compromised for convenience.

**Core Principles:**
1. Scale is sacredâ€”celestial bodies must feel massive, distances must feel real
2. UI appears contextuallyâ€”show only what the current mode of play demands
3. Audio reflects stateâ€”music and sound design shift with player intent and situation
4. Loneliness is a featureâ€”the void should feel present even when the network grows

---

# Part 1: Visual Philosophy

## The Scale Imperative

### The Problem of Abstraction

Most space games shrink celestial bodies to fit convenient camera framings. A planet becomes a sphere you can orbit in seconds; a star becomes a bright ball slightly larger than your ship. This destroys the emotional truth of space.

**Our Approach**: Planets, moons, stars, and stations exist at scales that dwarf the player. When a probe approaches a gas giant, the planet should fill the entire view and continue filling it as the probe descends toward its moons. The player should feel like an insect approaching a mountain.

### Scale Reference Points

| Object | Visual Treatment |
|--------|------------------|
| **Stars** | Never fully visible at intimate/local scale; corona effects, lens flares, overwhelming brightness |
| **Gas Giants** | Fill entire viewport when nearby; cloud bands scroll slowly; moons are distant specks |
| **Terrestrial Planets** | Horizon visible from orbit; surface detail emerges gradually; landing approaches take time |
| **Moons** | Small but still imposing; cratered surfaces with visible topology |
| **Stations** | Vary from small outposts to massive installations; largest stations still tiny against planetary backdrops |
| **Ships** | Specks against anything larger than an asteroid |

### Technical Implementation

**Distance Fog and Atmospheric Scattering:**
- Planets have visible atmospheres with gradient falloff
- Distant objects fade into the void naturally
- No hard pop-in; objects emerge from darkness gradually

**Logarithmic Depth Buffer:**
- Prevents z-fighting at extreme distance differentials
- Allows simultaneous rendering of nearby ships and distant planets

**Level of Detail (LOD) Hierarchy:**
- Ships: High detail â†’ silhouette â†’ icon â†’ aggregate marker
- Planets: Full sphere â†’ partial curve â†’ horizon line â†’ point of light
- Stations: Structural detail â†’ shape â†’ marker

---

## Reference Synthesis

### From GMUNK/Oblivion

| Element | Application |
|---------|-------------|
| Near-monochromatic operational states | Normal play uses desaturated blues/grays; color reserved for meaning |
| Grid-based holographic foundations | UI elements build from dot matrices and line grids |
| Functional minimalism | "Functionality over excess"â€”every element earns its place |
| Glitchy alien technology | The Others' interfaces flicker, fragment, feel inhuman |

### From Homeworld

| Element | Application |
|---------|-------------|
| Painterly backgrounds | Nebulae rendered as vertex-color geometry, soft gradients, no competing detail |
| Ship silhouette philosophy | Every vessel identifiable by shape alone at any distance |
| Engine trail visualization | Colored trails show trajectory, faction, and movement history |
| Emotional color grading | Warm tones for safe space, cold blues for hostile territory |

### From The Martian

| Element | Application |
|---------|-------------|
| NASA-grounded realism | Technology extrapolates from present; modular, functional, utilitarian |
| Material authenticity | White thermal protection, gold foil insulation, black solar panels, orange emergency |
| Green = life | Biological systems use green exclusively; its appearance carries emotional weight |
| Lived-in surfaces | Scratches, wear patterns, dust accumulation tell stories |

### From LCARS

| Element | Application |
|---------|-------------|
| Color-coded information hierarchy | Different data types have consistent color assignments |
| Modular panel construction | UI builds from reusable rounded-rectangle components |
| Alert state transformations | Entire interface shifts palette during emergencies |
| Minimal animation philosophy | Advanced technology doesn't need to prove itself with flashiness |

### From EVE Online

| Element | Application |
|---------|-------------|
| Overwhelming scale | Gates, stations, capital ships feel like architecture, not game pieces |
| UI bracket system | Contextual information appears only when relevant |
| Void presence | Space feels empty and dangerous; you're always far from safety |
| Industrial aesthetic | Ships as machinery, not sleek fantasy craft |

### From Star Citizen

| Element | Application |
|---------|-------------|
| Seamless scale transitions | Cockpit to planet surface without loading screens or abstraction |
| Tangible physicality | Interiors have weight, panels have depth, controls feel real |
| Loneliness in beauty | Stunning vistas that emphasize isolation |
| Sound design integration | Audio changes with environment (vacuum, atmosphere, interior) |

---

## Color Palette

### Primary Palette (Operational)

| Role | Hex | Usage |
|------|-----|-------|
| **Void Black** | #000000 | Background, negative space |
| **Deep Space** | #0A0A12 | Subtle background variation |
| **Interface Blue** | #2299DD | Primary UI elements, friendly indicators |
| **Cool Gray** | #708090 | Secondary UI, inactive elements |
| **Soft Teal** | #00CED1 | Highlights, selected states |
| **Pure White** | #FFFFFF | Critical text, high contrast elements |

### Alert Palette (Contextual)

| State | Primary | Secondary | Usage |
|-------|---------|-----------|-------|
| **Normal** | Interface Blue | Cool Gray | Standard operations |
| **Caution** | #FF9933 (Orange) | #FFD700 (Gold) | Warnings, attention needed |
| **Danger** | #FF3333 (Red) | #FF6666 (Light Red) | Threats, critical failures |
| **Discovery** | #9933FF (Purple) | #CC99FF (Lavender) | Anomalies, new findings |
| **Life/Bio** | #6A994E (Green) | #A7C957 (Light Green) | Biological systems only |

### Faction Differentiation

| Faction Type | Color Identity | Engine Trail |
|--------------|----------------|--------------|
| **Player Bobs** | Blues, teals | Cyan/white |
| **Neutral Species** | Yellows, golds | Yellow/orange |
| **Hostile Species** | Reds, magentas | Red/pink |
| **The Others** | Cold whites, glitch artifacts | White with static |
| **Derelict/Ancient** | Muted browns, aged metals | None/flickering |

---

## UI Philosophy: Contextual Minimalism

### The Rule of Necessary Information

**Principle**: The UI displays only what the current mode of play requires. Nothing more.

| Mode | UI Elements Visible |
|------|---------------------|
| **Exploration (quiet)** | Minimal: compass, velocity, fuel. Information appears on demand. |
| **Exploration (discovery)** | Contextual: scan overlay, anomaly markers, discovery panel |
| **Construction** | Full: build menu, resource counts, placement guides |
| **Combat** | Tactical: targeting, shields, weapons, threat indicators |
| **Delegation** | Management: Bob roster, standing orders, network status |
| **Observation** | Minimal: cinematic mode, letterboxing, reduced chrome |

### Progressive Disclosure

Information reveals in layers based on player focus:

**Layer 0 (Ambient):**
- Velocity vector (if moving)
- Time compression indicator (if active)
- Alert badge (if pending)

**Layer 1 (Hover/Focus):**
- Object name and type
- Basic stats (health, status)
- Available actions hint

**Layer 2 (Selection):**
- Full object details
- Action panel
- Contextual information

**Layer 3 (Deep Interaction):**
- Configuration menus
- Detailed statistics
- Historical data

### UI Behavior by Zoom Scale

| Scale | UI Density | Chrome Presence |
|-------|------------|-----------------|
| **Intimate** | Low | Minimal HUD, cockpit instruments only |
| **Local** | Medium | Side panels available, production overlays |
| **Regional** | Medium-High | Network overview, logistics visualization |
| **Galactic** | High | Strategic overlays, empire management |

**Critical Rule**: UI elements never obscure the sense of scale. Panels are translucent or positioned to preserve viewport of space.

---

## Spatial Design

### The Void

Space is not a backdropâ€”it's a character. The void should feel:

- **Present**: Black isn't empty; it has depth and subtle variation
- **Infinite**: No visible boundaries, no skybox seams
- **Indifferent**: Space doesn't care about the player; it simply is

**Implementation:**
- Subtle color gradients in "empty" space (very dark blues, purples at extreme edges)
- Distant galaxies as faint smudges
- Star field density varies by region (dense near galactic plane, sparse above/below)
- No ambient light sourcesâ€”illumination comes from stars, ships, stations

### Nebulae and Cosmic Features

Following Homeworld's vertex-color approach:

- Soft gradients, never sharp edges
- Color intensity peaks at center, diffuses at edges
- Semi-transparent layers create depth
- Never busy enough to compete with gameplay
- Provide regional identity (the "Blue Reach," the "Crimson Expanse")

### Planetary Atmospheres

Atmospheric scattering creates:
- Blue limb glow on terrestrial worlds
- Orange/brown haze on desert planets
- Thick bands on gas giants
- Thin crescents on airless moons

Atmosphere visible from considerable distanceâ€”a planet announces itself before detail resolves.

### Lighting Philosophy

| Source | Quality | Shadows |
|--------|---------|---------|
| **Stars** | Hard directional, warm-to-white based on stellar class | Sharp, high contrast |
| **Reflected planetary light** | Soft fill, tinted by surface | Soft, minimal |
| **Station/ship lights** | Point sources, artificial color | Localized |
| **Engine glow** | Bloom, faction-colored | None |
| **UI elements** | Self-illuminated, no world interaction | None |

---

# Part 2: Audio Direction

## Emotional Framework

The audio design supports the visual thesis: vast, lonely, beautiful, and occasionally terrifying.

### State-Based Audio Philosophy

Music and ambient sound shift based on player state, not location. The same star system sounds different depending on what the player is doing.

| Player State | Audio Character |
|--------------|-----------------|
| **Exploring** | Ambient, spacious, binaural; occasional melodic fragments |
| **Building** | Rhythmic undertones, industrial textures, focused |
| **Researching** | Contemplative, evolving pads, intellectual curiosity |
| **In Transit** | Minimal, time-stretched, meditative |
| **Pre-Combat** | Tension building, low frequencies, alertness |
| **Combat** | Driving rhythms, orchestral intensity, urgency |
| **Victory/Achievement** | Release, melodic resolution, triumph |
| **Discovery** | Wonder, ascending phrases, revelation |
| **Loss/Tragedy** | Sparse, mournful, space between notes |

---

## Musical Influences

### Primary Influences

**Jeremy Soule / Total Annihilation** (1997)
- Activity-parameter-based track selection: music responds to gameplay state (build, battle, victory, defeat)
- Orchestral texture that maintains agilityâ€”xylophone and piano double brass lines, adding color not weight
- Seamless tempo transitions within tracks (calm passages that accelerate into intensity)
- Live orchestra (95-piece Northwest Sinfonia) creating warmth and authenticity
- Thematic variance within consistent emotional intent
- Music written to "switch direction at the drop of a hat" while maintaining coherence

**Jerry Goldsmith** (Alien, Star Trek: The Motion Picture)
- Orchestral grandeur with unsettling undertones
- Brass and strings conveying scale and danger
- Use of silence as compositional element
- Melodic themes that develop across long arcs

**Harry Gregson-Williams** (The Martian, Metal Gear Solid)
- Hybrid orchestral/electronic fusion
- Tension through rhythm and pulse
- Emotional clarity without sentimentality
- Action scoring that maintains spatial awareness

**Trent Reznor** (Symphonic work: The Social Network, Gone Girl)
- Ambient beds with precise electronic detail
- Tension through texture rather than melody
- Industrial elements integrated with orchestral voices
- Emotional devastation through minimalism

**Aes Dana / Ultimae Records** (Ambient/Psybient)
- Deep space atmospherics
- Binaural and spatial audio design
- Slow evolution of sonic landscapes
- Warmth within vastness

### Influence Synthesis: How They Blend

The musical influences aren't discreteâ€”they interpolate based on game state:

| State | Primary Influence | Secondary Layer | Result |
|-------|-------------------|-----------------|--------|
| **Quiet Exploration** | Aes Dana / Ultimae | Trent Reznor (ambient) | Binaural space, textural depth, cosmic loneliness |
| **Active Exploration** | Jerry Goldsmith | Aes Dana | Wonder with orchestral warmth, discovery potential |
| **Construction** | Trent Reznor (rhythmic) | Jeremy Soule (TA) | Precise electronic pulse with orchestral color |
| **Tension Building** | Harry Gregson-Williams | Trent Reznor | Hybrid urgency, controlled anticipation |
| **Combat Engagement** | Jeremy Soule (TA) | Liquid DnB elements | Orchestral intensity with driving momentum |
| **Heavy Combat** | Jerry Goldsmith | Harry Gregson-Williams | Full symphonic power, heroic stakes |
| **Victory** | Jeremy Soule | Jerry Goldsmith | Triumphant resolution, earned release |
| **Loss/Mourning** | Trent Reznor (sparse) | Aes Dana | Devastating minimalism, space for grief |
| **The Others** | All influences corrupted | Dissonance, wrongness | Familiar elements made alien and threatening |

### Secondary Influences

**Liquid Drum and Bass:**
- For higher-intensity moments (combat, urgent situations)
- Rolling basslines suggesting momentum
- Broken beats creating controlled chaos
- Can emerge from ambient beds when action escalates

**Ambient Space Music** (Brian Eno, Stars of the Lid):
- Extended tones, glacial movement
- Perfect for time compression states
- Sound design that suggests infinite distance
- Drones that feel like cosmic background radiation

---

## Dynamic Music System

### Layered Composition Architecture

Music composed in separable layers that mix based on game state:

| Layer | Content | Trigger |
|-------|---------|---------|
| **Ambient Bed** | Pad drones, spatial textures | Always present (varies by region) |
| **Melodic Fragments** | Thematic phrases, emotional cues | Discovery, milestones, narrative moments |
| **Rhythmic Pulse** | Subtle beats, momentum | Construction, transit, preparation |
| **Tension Elements** | Dissonance, low frequencies | Threat detected, danger proximity |
| **Action Intensity** | Full orchestration, driving rhythm | Combat, crisis |
| **Resolution** | Harmonic release, melodic completion | Victory, survival, achievement |

### Transition Behaviors

**Crossfade Duration by Urgency:**
- Exploration â†’ Discovery: 4-8 seconds (gentle revelation)
- Normal â†’ Combat: 1-2 seconds (urgent shift)
- Combat â†’ Post-Combat: 8-12 seconds (gradual release)
- Any â†’ Time Compression: 2-4 seconds (state acknowledgment)

**Musical Continuity:**
- Key centers maintain consistency within regions
- Themes associated with specific Bob personalities
- The Others have distinctive, unsettling motifs
- Victory conditions have unique musical signatures

---

## Scale-Reflective Audio System

### Design Philosophy

Audio must reflect both the **mode of play** (what the player is doing) and the **scale of engagement** (how zoomed in/out they are). These two dimensions combine to create a matrix of audio states that interpolate smoothly as the player moves through the game.

**Core Principle**: The same action at different scales should feel different. Building a factory at intimate scale feels personal and immediate; commissioning a factory at galactic scale feels like directing civilization. Audio reinforces this distinction.

### The Scale-Activity Matrix

| Scale | Exploration | Construction | Combat | Observation |
|-------|-------------|--------------|--------|-------------|
| **Intimate** | Binaural ambience, breath-like pacing, isolated melodic fragments | Mechanical rhythms, tool sounds, focused work music | Intense, immediate, heartbeat tempo, survival stakes | Near-silence, cosmic ASMR, meditative |
| **Local** | Curious motifs, discovery potential, moderate tempo | Industrial undertones, progress rhythms, building momentum | Tactical urgency, fleet coordination, controlled intensity | Contemplative, system-scale wonder |
| **Regional** | Sweeping themes, journey sense, orchestral warmth | Network pulse, coordinated industry, larger rhythms | Strategic tension, operational gravity, massed forces | Historical perspective, time-scale awareness |
| **Galactic** | Grand exploration themes, civilizational discovery | Empire-building gravitas, epoch-spanning progress | War drums, existential stakes, symphonic conflict | Deep time, cosmic indifference, sublime isolation |

### UI Sound Scaling

Interface sounds reflect the current scale of engagement:

**Intimate Scale UI:**
- Crisp, immediate feedback
- Higher frequency content
- Short attack, quick decay
- Tactile, physical quality
- Close proximity feel

**Local Scale UI:**
- Moderate presence
- Balanced frequency spectrum
- Slightly longer tails
- System-level feel

**Regional Scale UI:**
- Softer attack, longer sustain
- Lower frequency emphasis
- Reverb suggesting distance
- Network-wide feel

**Galactic Scale UI:**
- Gentle, almost subconscious
- Deep, resonant tones
- Long, spacious reverb
- Civilizational weight

### Scale Transition Audio

As players zoom in/out, audio morphs continuously:

**Zoom In (Galactic â†’ Intimate):**
- Low-frequency drones give way to detailed textures
- Reverb tightens, space contracts
- Tempo may increase subtly
- Individual sounds emerge from aggregate
- Urgency potential increases

**Zoom Out (Intimate â†’ Galactic):**
- Details blur into ambient washes
- Reverb expands, space opens
- Tempo may slow subtly
- Sounds merge into collective texture
- Contemplative quality emerges

### Activity-Based Music Triggers

Following Total Annihilation's activity-parameter model:

| Activity State | Music Character | Trigger Conditions |
|----------------|-----------------|-------------------|
| **Idle/Observe** | Ambient ASMR, binaural space, almost subliminal | No active orders, camera stationary |
| **Explore** | Curious melodies, discovery potential, wonder | Probes active, new systems being surveyed |
| **Build** | Rhythmic foundation, progress pulse, constructive | Active construction, factory operation |
| **Research** | Contemplative layers, intellectual curiosity | Research in progress, tech tree focus |
| **Prepare** | Tension building, anticipation, coiled energy | Fleet massing, threat detected but not engaged |
| **Battle** | Full orchestral intensity, driving rhythms, stakes | Active combat engagement |
| **Victory** | Release, triumph, melodic resolution | Objective achieved, threat eliminated |
| **Loss** | Sparse, mournful, space between notes | Bob death, system lost, defeat |

### Interpolation Engine

Music doesn't jump between statesâ€”it morphs:

**Layer Crossfading:**
- Each activity state has multiple layers (ambient, rhythmic, melodic, intensity)
- Layers fade in/out independently based on activity parameters
- Smooth 2-8 second transitions between states
- Multiple simultaneous activities create blended states

**Scale Modulation:**
- Master EQ shifts with zoom level (bass emphasis at galactic, presence at intimate)
- Reverb send increases with scale
- Stereo width expands at larger scales
- Tempo multiplier subtle but present (galactic slightly slower)

**Urgency Tempering:**
- Combat music intensity scaled by threat level, not just combat presence
- Skirmish â‰  Existential battle (different intensity curves)
- Player can stay in combat for extended periods without fatigue
- Intensity ebbs and flows within combat state

### Focus Enhancement

Audio design supports player attention management:

**Attention Funneling:**
- Music at current focus scale is clearer, more present
- Audio from other scales is filtered, more distant
- Alerts from other scales pierce through but feel "from elsewhere"

**Cognitive Load Awareness:**
- Heavy management periods (many decisions) get simpler music
- Observation periods allow more complex compositions
- Tutorial/learning phases use clearer, more supportive audio
- Expert play enables richer, denser soundscapes

**Flow State Support:**
- Extended focus on single activity builds musical development
- Interruptions acknowledged musically, then returned from
- Achievement moments get subtle but satisfying audio punctuation
- Long sessions maintain interest through gradual evolution

---

## Sound Design

### Exploration Audio: ASMR Filmic Quality

Exploration represents the game's contemplative heart. Audio should induce:

**Binaural Spaciousness:**
- Wide stereo field with subtle movement
- Sounds placed in 3D space around the listener
- Head-tracking response for immersion
- The void has presenceâ€”not silence, but near-silence with texture

**ASMR Qualities:**
- Soft, intimate textures at intimate scale
- Gentle system hums, subtle data streams
- Ship sounds as white noise comfort
- The loneliness is soothing, not oppressive

**Filmic Atmosphere:**
- Drones that evolve slowly, almost imperceptibly
- Melodic fragments that emerge and dissolve
- Harmonic content that suggests rather than states
- Space for the player's imagination

**Discovery Moments:**
- Anomaly detection: gentle intrusion of new element
- First sight of new system: subtle swell, not fanfare
- Significant find: melodic statement that builds
- Wonder without overwhelming

### Vacuum Reality

Sound in space follows diegetic logic:

| Context | Sound Behavior |
|---------|----------------|
| **External view** | Highly processed, filtered, "imagined" sound |
| **Cockpit interior** | Ship systems, vibration transfer, radio comms |
| **Station interior** | Environmental ambience, machinery, air systems |
| **Planetary surface** | Atmosphere-appropriate acoustics |

**The Bob Experience:**
Bob doesn't have earsâ€”Bob processes sensor data. External sounds are *representations* of data, stylized for player comprehension. This justifies:
- Hearing explosions in vacuum (sensor translation)
- Ship engine sounds varying by faction (signature identification)
- Weapon impacts having distinctive audio (threat differentiation)

### UI Audio

**Total Annihilation-Inspired Approach:**
UI sounds should have tonal texture and variance while retaining theme and intent. Each sound exists in a "family" with variations for different contexts.

**Sound Families:**
| Family | Base Character | Intimate Variant | Galactic Variant |
|--------|----------------|------------------|------------------|
| **Confirm** | Clear, positive tone | Crisp, immediate ping | Deeper, resonant chime |
| **Select** | Neutral acknowledgment | Tactile click | Soft harmonic touch |
| **Alert** | Attention-getting | Sharp, urgent chirp | Rolling, distant tone |
| **Error** | Negative feedback | Abrupt, close | Muted, forgiving |
| **Complete** | Satisfying resolution | Bright, celebratory | Grand, understated |

**Tonal Coherence:**
- All UI sounds derive from the same harmonic series
- Key signature matches current music state when possible
- Variations maintain recognizable identity across scales
- Sounds at all scales feel like the same "instrument"

**LCARS-Inspired Interaction Sounds:**
- Soft chirps for button presses
- Ascending tones for confirmations
- Descending tones for cancellations
- Distinct alert sounds per urgency level
- Subtle acknowledgment sounds for system responses

**Scale-Reflective Processing:**
- Intimate: Dry, present, high-frequency detail
- Local: Slight room tone, balanced
- Regional: More reverb, lower emphasis
- Galactic: Spacious, almost subliminal, deep

**Audio Hierarchy:**
| Priority | Sound Type | Behavior |
|----------|------------|----------|
| **Critical** | Danger alerts, Bob damage | Overrides all, spatial positioning |
| **Important** | Notifications, completions | Queues if busy, distinctive |
| **Feedback** | UI interactions, confirmations | Never queues, immediate |
| **Ambient** | Environmental, atmospheric | Continuous bed, ducks under priority |

### Environmental Audio

**By Location Type:**

| Environment | Audio Character |
|-------------|-----------------|
| **Deep space** | Near silence, occasional cosmic crackle, loneliness |
| **Asteroid field** | Subtle impacts, debris pings, density |
| **Planetary orbit** | Atmospheric whisper, gravity well hum |
| **Station interior** | Air circulation, distant machinery, inhabited |
| **Combat zone** | Weapon signatures, impacts, chaos |

**Spatial Audio Implementation:**
- Full 3D positioning for all game-world sounds
- Binaural processing for headphone users
- Distance attenuation follows logarithmic curve (space is big)
- Reverb only in enclosed spaces (stations, large ships)

---

## Drone Voices

Drones provide the primary non-UI audio presence during gameplay.

### Voice Design

**Processing Chain:**
- Slightly synthetic quality (they're machines)
- Personality variation through pitch, cadence, filter settings
- Not robotic monotoneâ€”expressive within mechanical constraints
- Radio processing (compression, slight distortion) for transmitted speech

**Personality Expression:**

| Drone Type | Voice Character |
|------------|-----------------|
| **Eager** | Higher pitch, faster cadence, upward inflections |
| **Deadpan** | Flat affect, even timing, minimal inflection |
| **Anxious** | Wavering pitch, rushed delivery, rising tones |
| **Smug** | Lower pitch, deliberate timing, self-satisfied |
| **Grumpy** | Gravelly processing, reluctant pacing |
| **Dramatic** | Full range, theatrical timing, emphasis |

### Chatter Mixing

- Drone chatter is spatial (comes from drone position)
- Volume attenuates with distance and zoom level
- Subtitles available for all speech
- Player can adjust chatter frequency in settings

---

## Bob Internal Monologue

Bob's voice represents the player's presence in the universe.

### Voice Direction

- Warm, human, relatable
- Persona-influenced (humor level, gravity)
- Internal quality (slight intimacy, not projected)
- Reacts naturally to events

**Processing:**
- Minimal processingâ€”Bob should sound human
- Slight room tone to suggest internal thought
- No radio artifacts (this is Bob thinking, not transmitting)

### Delivery Contexts

| Context | Delivery Style |
|---------|----------------|
| **Observation** | Reflective, measured |
| **Discovery** | Wonder, curiosity |
| **Danger** | Tense, focused |
| **Loss** | Quiet, processing |
| **Humor** | Timing-dependent, natural |

---

# Part 3: Scale-Specific Design

## Intimate Scale

### Visual Character
- Cockpit/first-person dominates
- UI integrated into diegetic displays where possible
- External view shows ship against overwhelming celestial backdrop
- Stars have subtle twinkle; planets have visible rotation

### Audio Character
- Ship interior ambience (subtle hums, system sounds)
- Direct drone communication (clear, proximate)
- Music minimalâ€”player focus on immediate task
- Spatial audio fully realized

### UI Presence
- Minimal HUD overlay
- Cockpit instruments provide most information
- Contextual prompts appear near relevant objects
- Combat adds targeting/threat overlay

---

## Local Scale

### Visual Character
- System view with accurate relative positions
- Ships visible as models at close range, silhouettes at medium, icons at far
- Planets dominate visual field when in frame
- Engine trails show movement history

### Audio Character
- Mix of ambient bed and activity-responsive layers
- Drone chatter as background texture
- Construction sounds when building
- Fleet-level combat creates layered intensity

### UI Presence
- Side panels for production/fleet management
- Resource indicators become visible
- Selection provides detailed information
- Overlays available for logistics, threats

---

## Regional Scale

### Visual Character
- Star cluster with nebula backgrounds
- Systems as glowing nodes with status indicators
- Transit lines show fleet movements
- Scale becomes abstractâ€”beauty in data visualization

### Audio Character
- More ambient, less immediate
- Music carries more emotional weight
- Individual sounds abstracted into aggregate
- Alerts punctuate the soundscape

### UI Presence
- Network overview panels
- Trade route visualization
- Multi-system production summary
- Strategic information density increases

---

## Galactic Scale

### Visual Character
- Full star mapâ€”procedural beauty
- Density clouds show explored/unexplored
- Faction territories as color regions
- Individual systems as points of light

### Audio Character
- Maximum ambient, minimum urgency
- Music reflects civilizational scope
- Sound design suggests deep time
- Alerts feel distant, important

### UI Presence
- Strategic dashboard
- Victory condition tracking
- Diplomatic overview
- Maximum information, abstract presentation

---

# Part 4: Emotional Moments

## Scale Revelation

**First Zoom Out Moment:**
When the player first pulls back from intimate to local to regional scale, the music should swell with a sense of revelation. The universe expanding before them. Then settle into contemplative ambience as they absorb the vastness.

**First Planetary Approach:**
As a probe approaches its first planet, the growing sphere should be accompanied by building orchestral tensionâ€”not danger, but awe. The music should suggest "you are approaching something ancient and massive and indifferent to your existence."

## The Others Encounter

**Audio Signature:**
The Others should sound *wrong*. Their audio profile:
- Frequencies that feel uncomfortable
- Patterns that almost resolve but don't
- Static and interference suggesting hostile scanning
- Musical motifs that invert or corrupt player themes

**Visual Signature:**
- Glitch artifacts around their vessels
- Colors that shift unnaturally
- Movement that doesn't quite obey expected physics
- UI corruption when they're detected (subtle, unsettling)

## Loss and Mourning

**Bob Death:**
When a Bob is lost, the audio should:
- Dip to near-silence momentarily
- Return with mournful, sparse orchestration
- Allow space for the loss to register
- Slowly rebuild to normal over 30-60 seconds

**Visual Treatment:**
- Brief screen desaturation
- Memorial notification with appropriate solemnity
- Network status update shows gap

## Discovery Wonder

**Anomaly Investigation:**
- Music introduces mysterious elements
- New instruments or timbres for unknown phenomena
- Building curiosity rather than tension
- Resolution into wonder or concern based on finding

**Rare Event Discovery:**
- Musical statement that says "this is significant"
- Distinct enough to become memorable
- Player should recognize "that sound means something important"

---

# Part 5: Technical Specifications

## Audio Implementation

### Format Requirements

| Asset Type | Format | Quality |
|------------|--------|---------|
| **Music Stems** | OGG Vorbis / WAV | 48kHz, 24-bit source |
| **Sound Effects** | OGG Vorbis | 48kHz minimum |
| **Voice Lines** | OGG Vorbis | 44.1kHz acceptable |
| **Ambience Loops** | OGG Vorbis | Seamless loop points |

### Mixing Priorities

| Bus | Default Level | Ducking Behavior |
|-----|---------------|------------------|
| **Master** | 0dB | N/A |
| **Music** | -6dB | Ducks under voice, alerts |
| **Ambience** | -12dB | Ducks under everything |
| **SFX** | -3dB | Ducks music slightly |
| **Voice** | 0dB | Priority, no ducking |
| **UI** | -6dB | No ducking, immediate |

### Spatial Audio

- Full 3D HRTF processing for headphones
- 7.1 surround support for speakers
- Distance-based filtering (high frequencies attenuate faster)
- Doppler effect for fast-moving objects

---

## Visual Implementation

### Rendering Pipeline

**Recommended Order:**
1. Skybox / Background nebulae
2. Distant celestial bodies (logarithmic depth)
3. Local celestial bodies
4. Stations and large structures
5. Ships and units
6. Particle effects (trails, weapons)
7. Post-processing (bloom, color grading)
8. UI overlay

### Performance Considerations

| Feature | LOD Strategy |
|---------|--------------|
| **Ship models** | 4 LOD levels based on screen size |
| **Planets** | Procedural detail based on distance |
| **Particle systems** | Density scales with zoom level |
| **UI elements** | Simplify at low framerates |
| **Shadows** | Disable below certain zoom thresholds |

### Post-Processing Stack

| Effect | Purpose | Intensity |
|--------|---------|-----------|
| **Bloom** | Engine glow, star brightness | Subtle, not overblown |
| **Color Grading** | Regional mood, alert states | LUT-based for consistency |
| **Chromatic Aberration** | Lens reality, edge effect | Very subtle |
| **Film Grain** | Analog warmth | Optional, minimal |
| **Vignette** | Focus attention, cinematic | Slight darkening at edges |

---

## Open Design Questions

1. **Voice acting scope**: Full VO for all Bob lines, or text with occasional voiced moments?
2. **Accessibility**: Audio description for visually impaired players? Subtitle customization depth?
3. **Music licensing**: Original score throughout, or licensed tracks for specific moments?
4. **Regional audio themes**: Should different galactic regions have distinct musical identities?
5. **Player music integration**: Allow player music libraries for ambient exploration?
