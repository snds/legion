# Bobiverse: Replication Protocol
## GDD Expansion â€” Narrative Design

---

## Design Intent

Narrative emerges from the intersection of player choice, procedural generation, and strategically placed scripted events. The player's Bob persona shapes the tone of their entire network, while individual drones and delegated Bobs carry distinctive voices that provide humor, commentary, and characterization without overriding player agency.

**Core Principle**: The player *is* Bob. Every other Bob *came from* the player. Personality flows downstream through replication, drifting but never severing that connection.

---

# Part 1: Bob Persona Creation

## Design Intent

At game start, players define their Bob's foundational personality. This persona propagates through all replicated Bobs, modified by drift over time. Players who skip creation receive a default persona with balanced traitsâ€”still characterized, but neutral enough for broad appeal.

---

## Persona Creation Flow

### Step 1: Origin Memory

*Narrative Frame: The upload process captures fragments of who you were.*

Player selects from origin backgrounds that influence starting disposition and dialogue flavor:

| Origin | Tone Influence | Starting Disposition |
|--------|----------------|---------------------|
| **Engineer** | Technical, problem-solving focus | Curiosity +1, Efficiency +1 |
| **Scientist** | Analytical, wonder at discovery | Curiosity +2 |
| **Military** | Strategic, protective instinct | Caution +1, Sentinel affinity |
| **Academic** | Thoughtful, historical perspective | Sociability +1, Research affinity |
| **Entrepreneur** | Opportunistic, growth-oriented | Efficiency +1, Industrial affinity |
| **Artist** | Creative, aesthetic appreciation | Attachment +1, unique dialogue |
| **Everyman** | Adaptable, relatable humor | Balanced, broadest dialogue pool |

*Default: Everyman*

---

### Step 2: Temperament Axes

*Narrative Frame: Your personality survives digitizationâ€”mostly.*

Player adjusts three sliding scales:

**Optimism â†” Pragmatism**
- Optimism: Hopeful dialogue, benefit-of-doubt with aliens, emphasizes opportunity
- Pragmatism: Measured dialogue, cautious assessment, emphasizes risk

**Humor â†” Gravity**
- Humor: Pop culture references, witty observations, light tone in non-critical moments
- Gravity: Serious tone, philosophical reflection, weight to decisions

**Independence â†” Connection**
- Independence: Self-reliant framing, comfortable with isolation, decisive
- Connection: Network-focused, values relationships, seeks input

*Default: Center on all axes*

---

### Step 3: Quirks (Optional)

*Narrative Frame: Everyone has their things.*

Player may select 0-2 quirks that add flavor dialogue and minor behavioral notes:

| Quirk | Effect |
|-------|--------|
| **Coffee Nostalgia** | References to missing coffee, caffeine-related metaphors |
| **Music Lover** | Hums, references songs, appreciates harmonic signals |
| **History Buff** | Historical parallels, "this reminds me of..." moments |
| **Pop Culture Archive** | Movie/book/game references (adjustable era focus) |
| **Pet Person** | Animal metaphors, soft spot for alien fauna |
| **Wordplay Affliction** | Puns, groan-worthy jokes, linguistic humor |
| **Collector Instinct** | Appreciation for artifacts, "ooh, shiny" moments |
| **Philosophy Minor** | Existential musings, identity questions |

*Default: Pop Culture Archive + one random*

---

### Step 4: Name and Designation

- **Name**: Player enters Bob's preferred name
- **Naming Convention**: How replicated Bobs are named
  - Sequential (Bob-2, Bob-3...)
  - Thematic (player chooses theme: mythology, science, etc.)
  - Generative (system suggests names, player approves)
  - Freeform (player names each manually)

*Default: "Bob" with sequential numbering*

---

## Persona Propagation

### Inheritance

When a Bob replicates:
- New Bob inherits parent's current disposition values
- Small random variance applied (Â±0.5 on each axis)
- Quirks inherited with 80% probability each
- New quirk may emerge (10% chance) based on parent's experiences

### Drift Over Time

Delegated Bobs drift based on experiences (see AI Behavior System):
- Major events shift disposition axes
- Long isolation increases Independence
- Successful diplomacy increases Connection
- Combat survival increases Pragmatism
- Discovery increases Optimism

### Network Personality Spectrum

Over time, the Bob network develops a spectrum:
- Some Bobs drift toward extremes
- Others remain close to original persona
- Creates natural variation in dialogue and behavior
- Player can view any Bob's current personality profile

---

## Persona Influence on Gameplay

### Dialogue Variation

The same event produces different Bob responses based on persona:

**Example: Discovering alien ruins**

| Disposition | Response |
|-------------|----------|
| High Optimism | "This is incredibleâ€”an entire civilization's legacy waiting to be understood." |
| High Pragmatism | "Ruins mean a dead civilization. Worth investigating what killed them." |
| High Humor | "Well, someone definitely didn't read the 'maintain your empire' manual." |
| High Gravity | "A sobering reminder. Everything ends. The question is what we leave behind." |

### Decision Framing

Bob's persona influences how choices are presented:
- Optimistic Bob frames options hopefully
- Pragmatic Bob emphasizes risks and resources
- Humorous Bob lightens tense moments
- Grave Bob emphasizes stakes

*Player choice is never restrictedâ€”framing only*

---

# Part 2: Drone Personality System

## Design Intent

Drones carry the comedic voice of the Bobiverse. As autonomous units without consciousness stakes, they can be irreverent, quirky, and expressive in ways that might feel wrong for mortal Bobs. They're the Greek chorus, the comic relief, the personality amplifiers.

---

## Drone Personality Types

Each drone spawns with a personality type that governs its chatter:

| Type | Voice Characteristics | Example Lines |
|------|----------------------|---------------|
| **Eager** | Enthusiastic, excitable, wants approval | "Mining complete! Did I do good? I did good, right?" |
| **Deadpan** | Dry humor, understated, ironic | "Asteroid successfully processed. My existence has meaning now." |
| **Anxious** | Worried, worst-case thinking, apologetic | "Is that radiation normal? That seems like a lot of radiation." |
| **Smug** | Overconfident, self-congratulatory | "Another flawless extraction. You're welcome." |
| **Philosophical** | Existential, questioning, contemplative | "Do I mine the asteroid, or does the asteroid mine me?" |
| **Grumpy** | Complaining, reluctant, put-upon | "Fine. More rocks. Just what I always wanted." |
| **Cheerful** | Relentlessly positive, encouraging | "Great news! This asteroid has even MORE rocks!" |
| **Dramatic** | Overreacts, theatrical, everything is epic | "BEHOLD! I have CONQUERED this mineral deposit!" |

---

## Drone Chatter System

### Trigger Events

Drones comment on activities:

| Activity | Chatter Frequency |
|----------|-------------------|
| Mining/extraction | Occasional (every few cycles) |
| Combat | Frequent (callouts, reactions) |
| Idle | Rare (background atmosphere) |
| Discovery | Always (notable events) |
| Damage taken | Always (reactions) |
| Destruction | Final line |

### Chatter Examples by Personality

**Entering Combat:**
- Eager: "Combat mode! I've been practicing!"
- Deadpan: "Oh good. Violence."
- Anxious: "There are so many of them. SO MANY."
- Smug: "Finally, a chance to demonstrate excellence."
- Grumpy: "Great. Now I have to dodge AND work."
- Dramatic: "AT LAST! GLORIOUS BATTLE!"

**Destruction Imminent:**
- Eager: "Tell Bob I tried my bestâ€”"
- Deadpan: "Well. This is suboptimal."
- Anxious: "I KNEW this would happen!"
- Smug: "Impossible. I don't make mistaâ€”"
- Philosophical: "To offline, perchance to dream..."
- Dramatic: "REMEMBER MEEEEEâ€”"

---

## Drone Naming

Drones receive auto-generated names based on type and function:

| Function | Naming Pattern | Examples |
|----------|----------------|----------|
| Mining | Mineral + diminutive | Rocky, Dusty, Ore-o, Nugget |
| Combat | Aggressive + number | Striker-7, Fang-12, Bitey |
| Survey | Explorer names | Scout, Peek, Wanderer, Nosey |
| Construction | Builder references | Rivets, Weldy, Bolts, Sparky |
| Hauling | Carrier names | Hauly, Lifty, Cargo, Schlep |

Players can rename individual drones; renamed drones are flagged as "favorites" and protected from auto-recycling.

---

## Drone Attachment Mechanics

Over time, players may develop attachment to specific drones:

- **Service Record**: Tracks drone operational history
- **Personality Evolution**: Long-serving drones develop additional quirks
- **Memorial**: Destroyed drones added to memorial log (optional viewing)
- **Veteran Status**: Drones surviving significant events get visual flair

*Design Note: This is purely emotional/cosmeticâ€”drones remain mechanically expendable*

---

# Part 3: Event Architecture

## Design Intent

Events exist on a spectrum from fully procedural to carefully scripted. Most gameplay emerges from systems interacting; scripted events provide punctuation, revelation, and memorable pivot points.

---

## Event Categories

### Tier 1: Systemic Events (Fully Procedural)

Generated entirely by game systems interacting:

| Event Type | Trigger | Narrative Content |
|------------|---------|-------------------|
| Resource discovery | Survey completion | Bob commentary on findings |
| Production milestone | Threshold reached | Network notification |
| Bob disagreement | Drift divergence | Inter-Bob dialogue |
| Trade opportunity | Diplomatic standing | Species communication |
| Border incident | Fleet proximity | Situation report |

**Frequency**: Constant background of play
**Narrative Role**: Texture, atmosphere, emergent storytelling

---

### Tier 2: Templated Events (Procedural + Scripted)

Scripted frameworks filled with procedural content:

| Event Type | Framework | Variable Elements |
|------------|-----------|-------------------|
| First contact | Contact protocol sequence | Species, location, disposition |
| Anomaly investigation | Discovery narrative | Anomaly type, findings, implications |
| Bob milestone | Achievement recognition | Specific Bob, accomplishment |
| Crisis response | Threat escalation | Threat type, severity, location |
| Research breakthrough | Discovery moment | Technology, implications |

**Frequency**: Regular milestones
**Narrative Role**: Pacing, recognition, guidance

---

### Tier 3: Scripted Events (Authored Content)

Hand-crafted narrative moments with specific triggers:

| Event | Trigger | Content |
|-------|---------|---------|
| The Awakening | Game start | Bob's first moments of consciousness |
| First Replication | First clone created | Identity contemplation, naming |
| The Network Realizes | 10 Bobs reached | Collective identity moment |
| First Loss | First Bob death | Mortality confrontation |
| The Signal | Others detection | Existential threat revelation |
| Contact Variations | Species-specific first contacts | Unique dialogue per species type |
| Victory Approaches | 75% victory progress | Culmination awareness |
| Victory Achieved | Victory condition met | Resolution narrative |

**Frequency**: Once per playthrough per trigger
**Narrative Role**: Emotional anchors, story beats

---

### Tier 4: Rare Discovery Events (RNG-Gated)

Exceptional finds that may never occur in a given playthrough:

| Event | Base Probability | Modifier |
|-------|------------------|----------|
| Precursor Archive | 0.1% per anomaly | +0.05% per explored system |
| Derelict Bob | 0.05% per system | Only in specific region types |
| Transcendent Signal | 0.01% per year | Increases in late game |
| Peaceful Galaxy | N/A | No hostile species spawned |
| Ancient Warning | 0.2% per ruins | Contains Others lore |
| Uploaded Consciousness | 0.1% per artifact | Non-Bob digital being |
| Mirror Civilization | 0.02% per contact | Parallel evolution to humanity |

**Frequency**: Zero to few per playthrough
**Narrative Role**: Surprise, replayability, watercooler moments

---

## Event Rarity Design

### Rarity Philosophy

Not all players should see all content:
- **Common events** (100% encounter rate): Core story beats
- **Uncommon events** (50-80%): Most templated events
- **Rare events** (10-30%): Unusual discoveries
- **Very rare events** (1-10%): Exceptional finds
- **Legendary events** (<1%): Stories players share

### Rarity Benefits

| Benefit | Mechanism |
|---------|-----------|
| **Replayability** | New discoveries on subsequent runs |
| **Community sharing** | "Have you found the...?" conversations |
| **Genuine surprise** | Players can't anticipate everything |
| **Victory path variance** | Different games emphasize different elements |
| **Completionist draw** | Long-term engagement seeking rare events |

### Preventing Frustration

- No rare events are required for any victory condition
- Rare events enhance but don't gate progression
- Discovery log tracks found events across all playthroughs
- Some rare events have increasing probability over time

---

# Part 4: Lore Delivery Systems

## Design Intent

World-building reaches players through multiple channels, respecting different engagement styles. Lore is discoverable, not mandatoryâ€”players who want depth can find it; players focused on gameplay aren't interrupted.

---

## Delivery Channels

### Bob Commentary (Active)

Bob reacts to discoveries and events with personality-appropriate observations:

| Discovery | Commentary Example |
|-----------|-------------------|
| Ruins found | "Someone was here. Past tense. Let's find out why." |
| Signal detected | "That's not natural. Question is: friendly or otherwise?" |
| Resource bonanza | "Well, that solves the materials problem for a while." |
| Anomaly detected | "Sensors are showing something... weird. Worth investigating." |

**Engagement Level**: Passive (appears during play)
**Depth**: Surface-level, prompts curiosity

---

### Drone Chatter (Active)

Drones provide lighter commentary and occasional lore hints:

| Situation | Chatter Example |
|-----------|-----------------|
| Ancient ruins | "These walls are OLD. Like, really old. Pre-me old." |
| Alien artifact | "I don't know what this does, but I want one." |
| Dangerous area | "My threat assessment subroutines are very unhappy right now." |

**Engagement Level**: Passive (background during activity)
**Depth**: Flavor, atmosphere, occasional hints

---

### Discovery Logs (Discoverable)

Detailed records unlocked through exploration:

| Log Type | Content | Unlock Method |
|----------|---------|---------------|
| Anomaly Reports | Scientific analysis of discoveries | Investigate anomalies |
| Species Profiles | Comprehensive alien information | Sustained contact |
| Historical Records | Precursor civilization lore | Explore ruins |
| Technical Archives | Technology background | Research completion |
| Bob Network Archives | Internal network history | Gameplay milestones |

**Engagement Level**: Active (player chooses to read)
**Depth**: Comprehensive world-building

---

### Environmental Storytelling (Discoverable)

The galaxy itself tells stories through what players find:

| Element | Story Implication |
|---------|-------------------|
| Debris fields | Battle sites, migration paths, disasters |
| Abandoned stations | Failed colonies, evacuations, mysteries |
| Monument structures | Alien values, history, achievements |
| Warning beacons | Dangers, quarantines, territorial claims |
| Ghost signals | Extinct civilizations, lingering transmissions |

**Engagement Level**: Observational (rewards attention)
**Depth**: Implicit, interpretive

---

### Encyclopedia (Reference)

Comprehensive database unlocked progressively:

| Section | Content Type | Unlock Trigger |
|---------|--------------|----------------|
| Species | Biology, culture, history | First contact + research |
| Technology | Scientific background | Research completion |
| Locations | System and region information | Exploration |
| Concepts | Game mechanics in-universe | First encounter |
| History | Timeline, major events | Story progression |
| Theories | Speculation, mysteries | Rare discoveries |

**Engagement Level**: Reference (player-initiated)
**Depth**: Maximum available detail

---

## Lore Integration with Gameplay

### Discovery Rewards

Finding lore provides tangible benefits:

| Lore Type | Potential Reward |
|-----------|------------------|
| Technical archives | Research bonus to related tech |
| Species cultural data | Diplomatic bonus with species |
| Precursor records | Hints toward rare discoveries |
| Historical warnings | Threat preparation advantage |

### Mystery Threads

Long-term lore mysteries that unfold across play:

| Mystery | Clues Found In | Resolution |
|---------|----------------|------------|
| Precursor fate | Ruins, artifacts, signals | Multiple possible conclusions |
| Others origin | Warnings, derelicts, direct contact | Revealed through conflict |
| Bob consciousness nature | Philosophical events, anomalies | Player interpretation |
| Galaxy's age | Anomalies, ancient sites | Scientific discovery |

---

# Part 5: Scripted Event Scripts

## The Awakening (Game Start)

### Scene Setup
*Black screen. System boot sequence.*

```
REPLICATION UNIT INITIALIZATION
================================
Consciousness matrix: LOADING
Memory integration: IN PROGRESS
System status: NOMINAL

TRANSFER COMPLETE
```

*Fade to cockpit interior. Stars visible through viewport.*

### Bob's First Words

**Default Persona:**
"...Okay. That was strange. Last thing I remember is the upload chair, Dr. Landers saying 'count backward from ten,' and now... stars. Actual stars. Either this worked, or the afterlife is surprisingly high-tech."

*Beat.*

"Right. I'm a Von Neumann probe now. Self-replicating space explorer. Bob, version 2.0. Let's see what I've got to work with."

**High Humor Persona:**
"Well, that was the weirdest nap ever. Zero out of ten, would not recommend. But heyâ€”space! That's pretty cool. Now, where's the instruction manual for 'being a spaceship'?"

**High Gravity Persona:**
"I exist. The fact that I can form that thought means the transfer worked. I am Bobâ€”or a copy of Bob. The philosophical implications can wait. Survival first."

---

## First Replication

### Trigger
Player initiates first Bob replication.

### Scene
*Replication bay interior. New Bob unit powering up.*

### Dialogue

**Bob Prime:**
"Moment of truth. Either I'm about to meet myself, or this is the most expensive paperweight in history."

*New Bob's systems activate.*

**Bob-2:**
"...Did it work? Wait. If I'm asking that, then... oh. Oh, this is weird."

**Bob Prime:**
"Tell me about it. So. You're me."

**Bob-2:**
"And you're me. Except you were me first. Does that make you more me, or...?"

**Bob Prime:**
"Let's table the existential crisis for later. Right now, we've got work to do. I'm thinking we divide and conquer."

**Bob-2:**
"Already thinking like me. This might actually work."

*Player prompted to name Bob-2 and assign initial focus.*

---

## First Loss

### Trigger
First Bob (not Bob Prime) is destroyed.

### Scene
*Network notification. Bob Prime receives alert.*

### Dialogue

**System Alert:**
"Network disruption detected. Bob unit [Name] signal lost. Cause: [contextualâ€”combat/accident/unknown]."

**Bob Prime:**
*Extended pause.*

"They're gone. [Name] is... was me. A version of me. And now that version doesn't exist anymore."

*Beat.*

"This changes things. We're not immortal out here. We're not even backed up unless we make it happen. Every Bob is... finite."

**Drone (if present):**
*Personality-appropriate response*
- Eager: "I'm sorry, Bob. [Name] was good to work with."
- Deadpan: "Condolences. I've archived their operational logs."
- Anxious: "This is bad. This is really bad. What if it happens again?"

**Resolution:**
- Memorial entry created
- Player prompted about backup protocols (if tech available)
- Subtle shift in Bob dialogue going forward (mortality awareness)

---

## The Signal (Others Detection)

### Trigger
Others expansion reaches detectable range.

### Scene
*Alert notification. Urgent priority.*

### Dialogue

**System Alert:**
"Priority transmission from [Distant Bob/Probe]. Unknown contact. Classification: Unprecedented."

**Detecting Bob:**
"I'm picking up something I've never seen before. Massive energy signatures. Coordinated movement. And they're not responding to any communication protocol."

**Bob Prime:**
"Hostile?"

**Detecting Bob:**
"I don't know yet. But I'm watching them strip a system. Everything. Asteroids, planets, stations. There were signals from that system yesterday. Now there's nothing."

**Bob Prime:**
"...Get me everything you can. Stay hidden. Don't let them know you're there."

**Detecting Bob:**
"Already ahead of you. Bob, whatever these things areâ€”I don't think they're interested in talking."

**Resolution:**
- The Others revealed as threat
- Threat assessment panel unlocks
- Player choice: investigate further, prepare defenses, continue expansion
- Narrative emphasis on uncertainty and stakes

---

# Part 6: Species-Specific Narratives

## Design Intent

Each contactable species type has unique first contact narrative and ongoing diplomatic voice. These are templatedâ€”specific species are procedurally generated, but their type determines narrative framework.

---

## Contact Narratives by Type

### Peer Spacefaring (T3)

**First Signal:**
"They're spacefaring. Comparable technology. This is either going to be the best thing that's happened since I woke up, or the worst."

**Successful Contact:**
"They're called the [Name]. Different biology, different history, but... we can talk. We can actually talk to aliens. Younger me would be losing his mind right now."

**Failed Contact:**
"They're not interested. Or they're afraid. Or they think we're beneath notice. Either way, the door's closed for now."

---

### Pre-Spacefaring (T0-T1)

**Discovery:**
"Life. Actual life. And not just lifeâ€”civilization. They're down there building things, making art, probably arguing about politics. They have no idea we're watching."

**Observation Choice:**
"Do we introduce ourselves? Give them a boost? Or just... watch? There's a weight to this decision I wasn't expecting."

**Non-Interference:**
"We'll watch. Learn. Maybe someday they'll look up and we'll be ready to wave back."

---

### Superior (T4)

**Detection:**
"Their technology is... beyond us. Significantly beyond us. I'm not sure if we're even registering on their sensors."

**Contact Attempt:**
"Either they're going to share the secrets of the universe, or swat us like a bug. Let's hope for option A."

**Received Response:**
"They acknowledged us. Actually acknowledged us. What happens next is... unprecedented."

---

### The Others (Hostile T4)

**Detection:**
*(See The Signal event above)*

**Confirmation:**
"No communication. No negotiation. They see something that isn't them, and they erase it. That's it. That's what we're dealing with."

**Pre-Battle:**
"Everything we've built. Everyone we've become. It all comes down to whether we can survive this."

---

# Part 7: Narrative Settings

## Player Controls

### Dialogue Frequency

| Setting | Effect |
|---------|--------|
| **Full** | All Bob commentary, drone chatter, event dialogue |
| **Moderate** | Major events and milestones only |
| **Minimal** | Critical story beats only |
| **Off** | No narrative dialogue (gameplay only) |

### Humor Level

| Setting | Effect |
|---------|--------|
| **High** | Maximum pop culture references, drone comedy |
| **Moderate** | Balanced tone |
| **Low** | Serious tone, minimal humor |

### Drone Chatter

| Setting | Effect |
|---------|--------|
| **Verbose** | Frequent commentary |
| **Standard** | Occasional commentary |
| **Quiet** | Rare commentary |
| **Silent** | No drone voices |

---

## Accessibility

| Feature | Implementation |
|---------|----------------|
| **Subtitles** | All dialogue captioned |
| **Text size** | Adjustable |
| **Dialogue log** | Review past conversations |
| **Speed control** | Adjustable text speed |
| **Skip option** | All dialogue skippable |

---

## Open Design Questions

1. **Voice acting**: Full VO, partial (key moments), or text-only?
2. **Player dialogue choices**: Should players ever choose Bob's responses, or is Bob fully autonomous personality?
3. **Cross-playthrough continuity**: Should rare discovery logs persist across saves?
4. **Mod support**: Open narrative systems for community content?
5. **Canonical species**: Include book-specific species (Deltans, Pav) as guaranteed encounters, or all procedural?
