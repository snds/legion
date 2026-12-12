# Bobiverse: Replication Protocol
## GDD Expansion â€” Onboarding & Tutorial Experience

---

## Design Intent

New players encounter interconnected systems that can overwhelm without proper introduction. The onboarding experience uses diegetic storytellingâ€”Bob awakening and discovering capabilitiesâ€”to teach mechanics through play rather than explanation. Players who prefer self-directed learning can skip freely, with granular re-entry points for specific systems.

**Core Principle**: Teach by doing, within the fiction. Every tutorial moment is a story moment.

---

# Part 1: Tutorial Structure

## Chapter Framework

The tutorial divides into **chapters** corresponding to major game systems. Each chapter is a self-contained lesson that can be completed, skipped, or revisited independently.

### Chapter Progression

| Chapter | Title | Systems Introduced | Approx. Duration |
|---------|-------|-------------------|------------------|
| **1** | Awakening | Basic controls, camera, UI orientation | 5-10 min |
| **2** | First Light | Resource scanning, extraction basics | 10-15 min |
| **3** | Building Foundations | Factory placement, production chains | 15-20 min |
| **4** | Reaching Out | Probe construction, system survey, exploration | 10-15 min |
| **5** | Replication | Bob cloning process, first delegation | 15-20 min |
| **6** | The Network Grows | Multi-Bob management, zoom scales, time compression | 15-20 min |
| **7** | First Contact | Alien detection, contact protocols, diplomacy basics | 10-15 min |
| **8** | Vigilance | Threat detection, combat basics, defense | 15-20 min |

**Total guided experience**: ~90-120 minutes (skippable at any point)

---

## Skip and Resume System

### Skip Options

**During Tutorial:**
- Pause menu â†’ "Skip Tutorial" â†’ Confirmation dialog
- "Skip This Chapter" option to advance to next chapter
- Skipping preserves completed chapter progress

**Skip Confirmation Dialog:**
```
You're about to skip the tutorial. You can return to any 
chapter from the Main Menu at any time.

[ ] Don't show this again

[Skip All]  [Skip Chapter]  [Cancel]
```

### Tutorial Menu (Title Screen)

Accessible from Main Menu â†’ "Tutorial"

```
TUTORIAL

Progress: Chapter 5 of 8 (62% Complete)

[Continue Tutorial]  â† Resume from current point
[Restart Tutorial]   â† Begin from Chapter 1

CHAPTERS
â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
â˜‘ 1. Awakening           [Replay]
â˜‘ 2. First Light         [Replay]
â˜‘ 3. Building Foundations [Replay]
â˜‘ 4. Reaching Out        [Replay]
â— 5. Replication         [Resume]
â—‹ 6. The Network Grows   [Locked]
â—‹ 7. First Contact       [Locked]
â—‹ 8. Vigilance           [Locked]

[Unlock All Chapters]  â† For experienced players
```

### In-Game Tutorial Access

From pause menu during any game:
- "Tutorial Refresher" â†’ Chapter select menu
- Launches tutorial chapter in isolated sandbox
- Returns to main game on completion

---

# Part 2: Chapter Narratives

## Chapter 1: Awakening

### Narrative Setup

*Black screen. System boot text scrolls.*

```
REPLICATION UNIT 1 â€” INITIALIZATION
Consciousness transfer... COMPLETE
System diagnostic... RUNNING
Location: Epsilon Eridani system
Status: OPERATIONAL
```

*Fade in to first-person cockpit view. Stars visible through viewport.*

**Bob (Internal Monologue):**
"Well. That was... something. Last thing I remember is the upload facility. Guess it worked. I'm... me? Let me figure out what I've got to work with here."

### Learning Objectives

1. Camera movement (look around cockpit/immediate space)
2. Zoom out to third-person view
3. Basic UI element identification
4. First movement commands
5. Accessing the menu/pause system

### Guided Moments

| Trigger | Guidance | Player Action |
|---------|----------|---------------|
| Initialization complete | "Try looking aroundâ€”I need to get my bearings." | Move camera |
| Camera moved | "Good. Let me pull back and see the whole ship." | Zoom out |
| Zoomed to third-person | UI elements highlight subtly | Observe UI |
| UI observed | "Navigation systems online. Let's see where I am." | Open star map |
| Map opened | Tutorial marker on local system | Click marker |

### Chapter Completion

**Bob:** "Okay. I know where I am, I can move, I can see. Time to figure out what I need to survive out here."

*Transition to Chapter 2 or return to menu.*

---

## Chapter 2: First Light

### Narrative Setup

*System view. Bob's ship orbits a rocky planet.*

**Bob:** "The manifest says I've got mining drones and a basic fabricator. But I need to find something worth mining first. Let me scan this rock."

### Learning Objectives

1. Activating scanner systems
2. Reading resource overlay
3. Identifying extraction sites
4. Deploying first mining operation
5. Understanding resource flow indicators

### Guided Moments

| Trigger | Guidance | Player Action |
|---------|----------|---------------|
| Chapter start | "Sensors show this planet has potential. Let me take a closer look." | Activate scanner |
| Scanner active | Resource deposits highlight on surface | Observe results |
| Deposits visible | "Iron and siliconâ€”exactly what I need. Time to set up extraction." | Select deposit |
| Deposit selected | Mining drone deployment tutorial | Deploy drone |
| Drone deployed | Resource flow begins | Observe flow |
| Flow established | "Good. Raw materials coming in. But I need to process them." | Complete |

### Chapter Completion

**Bob:** "Resources flowing. Now I need to turn raw ore into something useful."

---

## Chapter 3: Building Foundations

### Narrative Setup

*Orbital view of asteroid field or planetary surface.*

**Bob:** "I've got raw materials, but they're useless until I process them. Time to build my first real infrastructure."

### Learning Objectives

1. Accessing build menu
2. Understanding production chain display
3. Placing first refinery/smelter
4. Connecting logistics (conveyors/drones)
5. Observing production output
6. Basic adjacency concepts

### Guided Moments

| Trigger | Guidance | Player Action |
|---------|----------|---------------|
| Chapter start | "The fabricator can bootstrap basic structures. Let me see what I can build." | Open build menu |
| Build menu open | Production buildings highlighted | Browse options |
| Smelter selected | Placement ghost appears, valid locations shown | Place building |
| Building placed | "Now I need to connect it to the raw material supply." | Create logistics link |
| Link established | Production begins, refined output visible | Observe production |
| Production running | "Good throughput. If I put related buildings nearby..." | Place second building adjacent |
| Adjacency bonus triggers | Bonus indicator appears | Complete |

### Chapter Completion

**Bob:** "Now we're getting somewhere. But I can't stay in one spot foreverâ€”I need to know what else is out there."

---

## Chapter 4: Reaching Out

### Narrative Setup

*System map view showing unexplored regions.*

**Bob:** "This system might have everything I need, or it might be a dead end. Only one way to find out."

### Learning Objectives

1. Probe construction process
2. Setting survey targets
3. Understanding survey data returns
4. Processing anomaly discoveries
5. Identifying expansion candidates

### Guided Moments

| Trigger | Guidance | Player Action |
|---------|----------|---------------|
| Chapter start | "I should build some survey probesâ€”extend my reach without risking myself." | Access probe construction |
| Construction started | Build progress, resource cost displayed | Wait/observe |
| Probe complete | "Now where to send it? Let me check the system map." | Open system map |
| Map open | Unexplored regions highlighted | Select survey target |
| Target selected | Probe launches, travel time displayed | Wait (time compression hint) |
| Probe arrives | Survey data returns, discoveries listed | Review data |
| Anomaly found | "Interesting. Worth investigating personallyâ€”or maybe not." | Complete |

### Chapter Completion

**Bob:** "I'm getting a picture of this system. But one Bob can only do so much. The original plan called for... replication."

---

## Chapter 5: Replication

### Narrative Setup

*Fabrication facility view. Complex construction display.*

**Bob:** "This is the big one. Creating another me. Well, another instance. This is either the best idea or the worst idea. Let's find out."

### Learning Objectives

1. Replication resource requirements
2. Initiating replication sequence
3. Consciousness forking concept
4. Naming the new Bob
5. Initial delegation setup
6. Understanding Bob individuality

### Guided Moments

| Trigger | Guidance | Player Action |
|---------|----------|---------------|
| Chapter start | Resource requirements displayed | Review costs |
| Requirements reviewed | "I've got enough. Here goes nothing." | Initiate replication |
| Replication starts | Progress sequence, forking visualization | Observe |
| Replication complete | New Bob appears, naming prompt | Name new Bob |
| Bob named | "Welcome to existence, [Name]. Let me show you the ropes." | Interact with Bob-2 |
| Interaction | Delegation interface introduced | Assign first focus |
| Focus assigned | "Alright [Name], you handle [focus]. I'll take care of the rest." | Complete |

### Narrative Beat

**Bob-2:** "So I'm... you? But also not you?"

**Bob:** "That's the philosophical question of the millennium. For now, let's just say we're colleagues with very similar backgrounds."

### Chapter Completion

**Bob:** "Two of us now. This changes everything about how I approach... well, everything."

---

## Chapter 6: The Network Grows

### Narrative Setup

*Split view: two Bobs in different locations.*

**Bob:** "With [Bob-2] handling [assigned focus], I can focus on other priorities. But I need to manage my attentionâ€”I can't be everywhere at once. Well, not directly anyway."

### Learning Objectives

1. Zoom scale transitions (Local â†’ Regional)
2. Time compression relationship to zoom
3. Multi-Bob management interface
4. Setting autonomy levels
5. Reviewing delegated Bob activity
6. Standing orders configuration

### Guided Moments

| Trigger | Guidance | Player Action |
|---------|----------|---------------|
| Chapter start | "Let me pull back and see the bigger picture." | Zoom out to Regional |
| Regional view | Time compression activates, notice displayed | Observe time flow |
| Time observed | "[Bob-2] has been busy. Let me check their progress." | Select Bob-2 |
| Bob-2 selected | Activity summary displayed | Review activity |
| Activity reviewed | "They're doing fine, but I want more regular updates." | Open delegation settings |
| Settings open | Autonomy and reporting options | Adjust settings |
| Settings adjusted | Standing orders tutorial | Create standing order |
| Order created | "Good. Now I know what's happening even when I'm not watching." | Complete |

### Chapter Completion

**Bob:** "I'm starting to think like a network instead of an individual. That's going to take some getting used to."

---

## Chapter 7: First Contact

### Narrative Setup

*Alert notification: anomalous signal detected.*

**Bob:** "That's not a natural signal pattern. Someoneâ€”or somethingâ€”else is out here. Time to decide how to handle this."

### Learning Objectives

1. Interpreting contact alerts
2. Contact stage progression (Discovery)
3. First Contact Protocol configuration
4. Communication attempt process
5. Intent assessment basics
6. Diplomatic stance options

### Guided Moments

| Trigger | Guidance | Player Action |
|---------|----------|---------------|
| Alert received | "An artificial signal. Let me analyze it before doing anything rash." | Open contact panel |
| Panel open | Signal analysis, species classification in progress | Observe assessment |
| Assessment partial | "I need more data. A closer look, carefully." | Dispatch probe |
| Probe returns | Discovery stage information displayed | Review data |
| Data reviewed | "Decision time. Do I make contact or keep watching?" | First Contact Protocol prompt |
| Protocol configured | Contact attempt initiated (or observation continued) | Execute choice |
| Outcome displayed | Relationship panel introduced | Complete |

### Narrative Branch

*If contact attempted:*

**Bob:** "Well, they know I'm here now. Let's hope this was the right call."

*If observation continued:*

**Bob:** "Patience. I'll learn more by watching. For now."

### Chapter Completion

**Bob:** "The galaxy just got a lot more complicated. And probably more dangerous."

---

## Chapter 8: Vigilance

### Narrative Setup

*Alert notification: hostile contact detected.*

**Bob:** "Not all signals are friendly. Something out there is scanning usâ€”and I don't think it's curious in a good way."

### Learning Objectives

1. Threat assessment interface
2. Defensive infrastructure options
3. Ship design basics
4. Fleet composition fundamentals
5. Combat engagement (simplified encounter)
6. Bob survivability concepts

### Guided Moments

| Trigger | Guidance | Player Action |
|---------|----------|---------------|
| Alert received | "Hostile signatures. I need to prepare." | Open threat panel |
| Panel open | Threat level, estimated capability displayed | Review threat |
| Threat reviewed | "I should build some defensesâ€”and maybe something with teeth." | Open shipyard/defense menu |
| Menu open | Basic combat ship/platform options | Select construction |
| Construction started | "While that builds, let me think about positioning." | Place defensive structure |
| Defense placed | Enemy force approaches (scripted encounter) | Observe approach |
| Engagement begins | Combat tutorial (simplified, winnable) | Participate in combat |
| Combat resolved | "Close. Too close. I can't afford to lose... me." | Survivability options shown |
| Options reviewed | Risk tolerance, escape pod concepts introduced | Complete |

### Chapter Completion

**Bob:** "I survived. But out there, something a lot worse is probably waiting. Time to build like I mean it."

---

# Part 3: Contextual Guidance System

## Design Philosophy

Beyond the structured tutorial, the game provides ongoing guidance through contextual tooltips, suggestions, and milestone prompts. This system respects player experienceâ€”veterans can minimize it, newcomers can rely on it.

---

## Guidance Types

### Tooltips

**Hover Tooltips:**
- Appear when cursor rests on UI elements
- Brief explanation of function
- Hotkey reminder if applicable
- Delay before appearance (adjustable)

**First-Encounter Tooltips:**
- Appear once when a UI element is first seen
- Slightly more detailed than hover tooltips
- Dismissable, won't repeat for that element

### Advisor Prompts

In-universe guidance from Bob's internal monologue or network communications.

**Trigger Types:**

| Trigger | Example | Guidance |
|---------|---------|----------|
| **Milestone** | First interstellar probe launched | "Expansion begins. I should think about what happens when it arrives." |
| **Idle detection** | No orders issued for extended period | "Systems stable. Good time to review the networkâ€”or push forward." |
| **Opportunity** | Rich system discovered | "Those readings are impressive. Worth prioritizing." |
| **Risk** | Fleet approaching hostile territory | "Entering contested space. I should be ready for trouble." |
| **New system exposure** | First megaproject available | "The tech tree shows something newâ€”large-scale construction." |

### Contextual Hints

Subtle UI indicators that suggest actions without explicit prompts.

| Indicator | Meaning |
|-----------|---------|
| **Pulsing highlight** | Suggested next action |
| **Exclamation badge** | Requires attention |
| **Question mark badge** | Unexplored option available |
| **Faded element** | Prerequisites not met |
| **Locked icon** | Tech/resource requirement shown on hover |

---

## Guidance Frequency Settings

Accessible from Settings â†’ Gameplay â†’ Guidance

```
GUIDANCE SETTINGS

Tutorial Prompts
â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
[â—â—‹â—‹â—‹â—‹] Minimal â€” Critical warnings only
[â—‹â—â—‹â—‹â—‹] Reduced â€” Milestones and risks only  
[â—‹â—‹â—â—‹â—‹] Standard â€” Regular guidance (Default)
[â—‹â—‹â—‹â—â—‹] Detailed â€” Frequent tips and suggestions
[â—‹â—‹â—‹â—‹â—] Comprehensive â€” Maximum assistance

Tooltip Behavior
â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
Hover Delay:     [Fast â—â”€â”€â”€â—‹ Slow]
First-Encounter: [On â— / Off â—‹]
Hotkey Hints:    [On â— / Off â—‹]

Advisor Prompts
â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
Network Advice:  [On â— / Off â—‹]
Idle Suggestions:[On â— / Off â—‹]
Risk Warnings:   [On â— / Off â—‹]
Opportunity Tips:[On â— / Off â—‹]
```

### Adaptive Guidance

The system tracks player behavior and adjusts:

| Behavior Detected | Adjustment |
|-------------------|------------|
| Rapid UI navigation | Reduce hover delay |
| Frequent dismissal of tips | Offer to reduce frequency |
| Repeated failed actions | Offer specific guidance |
| Extended time in one scale | Remind of other scales |
| Feature unused for long period | Gentle reminder of existence |

---

# Part 4: Mid-Game System Introduction

## Design Philosophy

Systems like megastructures, advanced diplomacy, and existential threats don't appear in the tutorial. They're introduced through contextual moments when they become relevant.

---

## Introduction Triggers

### Technology Unlocks

When a player researches technology that enables new systems:

**Example: Megastructure Tech**

*Research complete notification*

**Bob:** "Dyson Swarm construction. I've been thinking about this theoretically, but now it's actually possible. The resource requirements are... significant. But the output..."

*UI highlights megaproject panel, brief tooltip explains access*

---

### First Encounters

When a player encounters a situation for the first time:

**Example: The Others Detection**

*Urgent alert notification*

**Bob:** "This signal pattern is different. Aggressive. Expansionist. And it's not responding to any communication protocol. This isn't diplomacyâ€”this is survival."

*Threat panel opens, The Others-specific information displayed*

---

### Network Milestones

When the player's network reaches significant thresholds:

**Example: 10 Bobs**

**Network Message:** "Bob network has reached 10 instances. Collective processing capacity enables new coordination options."

*Delegation interface shows new bulk-management features*

---

### Time-Based Prompts

For systems that become relevant after extended play:

**Example: First Interstellar Arrival (after sending probe)**

*Probe arrival notification*

**Bob:** "Data coming in from [system]. Years of waiting, and nowâ€”new possibilities. Or new problems."

*Regional zoom prompts if player is at local scale*

---

## Mid-Game Guidance Moments

| System | Trigger | Introduction |
|--------|---------|--------------|
| **Victory tracking** | ~25% progress toward any victory | Victory panel highlight, progress explanation |
| **Megastructures** | Tech unlocked | Megaproject panel introduction |
| **Advanced diplomacy** | Second species contacted | Alliance/treaty options explained |
| **The Others** | Detection event | Existential threat mechanics |
| **Network warfare** | Multi-system threat | Strategic scale coordination |
| **Blueprint sharing** | Second industrial system | Network blueprint library |

---

## Late-Game Reminders

As games extend, occasional reminders surface unused systems:

| Unused System | Reminder Trigger | Prompt |
|---------------|------------------|--------|
| **Diplomatic victory** | 50+ game years, low diplomatic activity | "The network grows, but relationships with other species remain undeveloped." |
| **Ship design** | Combat losses with default designs | "Standard ship configurations may not be optimal for current threats." |
| **Blueprint optimization** | Identical facilities across systems | "Blueprint efficiency varies by location. Adaptation might improve output." |

---

# Part 5: Help and Reference Systems

## In-Game Encyclopedia

Accessible from pause menu or dedicated hotkey.

### Structure

```
ENCYCLOPEDIA

GAME CONCEPTS
â”œâ”€â”€ The Bob Network
â”œâ”€â”€ Resources & Production
â”œâ”€â”€ Exploration & Expansion
â”œâ”€â”€ Diplomacy & Contact
â”œâ”€â”€ Combat & Defense
â””â”€â”€ Victory Conditions

MECHANICS
â”œâ”€â”€ Temporal Zoom
â”œâ”€â”€ Delegation System
â”œâ”€â”€ Factory Construction
â”œâ”€â”€ Ship Design
â”œâ”€â”€ Technology Research
â””â”€â”€ Threat Assessment

SPECIES & FACTIONS
â”œâ”€â”€ Bob Factions
â”œâ”€â”€ Discovered Species
â””â”€â”€ The Others

TUTORIAL
â””â”€â”€ [Chapter Access - Same as Title Menu]
```

### Entry Format

Each entry contains:
- **Overview**: Plain-language explanation
- **Key Concepts**: Bulleted mechanics summary
- **Related Entries**: Cross-links
- **Tips**: Strategic suggestions
- **Tutorial Link**: Jump to relevant chapter if applicable

---

## Loading Screen Tips

Brief hints displayed during loading:

**Categories:**
- Basic mechanics reminders
- Strategic suggestions
- Lore/flavor tidbits
- Feature highlights (especially underused features)

**Examples:**
- "Zooming out compresses time. Zooming in gives you precision at the cost of galactic time."
- "Industrial Bobs can propose blueprint improvements. Check their suggestions periodically."
- "The Others cannot be reasoned with. Preparation is your only defense."
- "Bob personality drift is influenced by their experiences. Two Bobs with different histories will behave differently."

---

## Context-Sensitive Help

### F1 Help Mode

Pressing F1 (or equivalent) enters help mode:
- Cursor changes to help indicator
- Clicking any UI element opens its encyclopedia entry
- Clicking game objects shows relevant mechanics
- Press F1 again or Escape to exit

### "What's This?" Tooltips

Extended tooltips available via modifier key (e.g., Ctrl+hover):
- More detailed than standard tooltip
- Links to encyclopedia entry
- Shows relationships to other systems

---

# Part 6: Onboarding Metrics

## Tutorial Analytics

Track player behavior to improve onboarding:

| Metric | Insight |
|--------|---------|
| **Chapter completion rates** | Which chapters are skipped most? |
| **Time per chapter** | Which chapters take too long? |
| **Retry frequency** | Which chapters cause confusion? |
| **Skip timing** | When do players abandon tutorial? |
| **Refresher usage** | Which chapters need revisiting? |

## Guidance Analytics

| Metric | Insight |
|--------|---------|
| **Tooltip dismissal speed** | Are tooltips too long/short? |
| **Advisor prompt engagement** | Do players follow suggestions? |
| **Feature discovery time** | How long until players find key features? |
| **Settings changes** | Do players reduce/increase guidance? |

---

# Part 7: Accessibility Considerations

## Tutorial Accessibility

| Feature | Implementation |
|---------|----------------|
| **Subtitle options** | All Bob dialogue subtitled, customizable size/contrast |
| **Pace control** | Player advances dialogue, no forced timing |
| **Repeat option** | Replay any dialogue or guidance moment |
| **Alternative inputs** | All tutorial actions achievable via multiple input methods |
| **Colorblind modes** | Tutorial highlights respect colorblind settings |

## Guidance Accessibility

| Feature | Implementation |
|---------|----------------|
| **Screen reader support** | All tooltips and prompts readable |
| **Audio cues** | Optional audio indicators for guidance events |
| **Reduced motion** | Pulsing highlights can be static indicators |
| **High contrast** | All guidance UI respects high contrast mode |

---

## Open Design Questions

1. **Tutorial save**: Should tutorial progress save independently from main game?
2. **Tutorial difficulty**: Should tutorial combat be easier than main game, or representative?
3. **Multiplayer tutorial**: Separate cooperative tutorial, or single-player only?
4. **Tutorial rewards**: Cosmetic unlocks for completing all chapters?
5. **Speedrun mode**: Option to accelerate tutorial for experienced players replaying?
