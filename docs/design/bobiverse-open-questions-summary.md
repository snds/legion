# Bobiverse: Replication Protocol
## Open Design Questions Summary

**Companion Document to**: Bobiverse: Replication Protocol â€” Complete Game Design Document  
**Purpose**: Consolidated reference of all unresolved design decisions requiring stakeholder input before production

---

## How to Use This Document

Each question is categorized by game system and includes:
- The specific design question
- Context for why this decision matters
- Reference to the relevant section in the main GDD
- Suggested decision framework where applicable

Questions marked with **[BLOCKING]** should be resolved before vertical slice development.  
Questions marked with **[SHIP]** can be deferred until closer to launch.  
Questions marked with **[POST-LAUNCH]** can be addressed through updates or expansions.

---

# Core Systems

## Multiplayer Architecture

| Priority | **[BLOCKING]** |
|----------|----------------|
| **Question** | Cooperative Bob network? Competitive separate origins? |
| **Context** | Multiplayer structure fundamentally affects network architecture, progression systems, and victory conditions. A cooperative model shares the Bob network; competitive creates separate civilizations. |
| **GDD Reference** | Section 1: High Concept & Design Pillars |
| **Decision Framework** | Consider: target audience preference, technical complexity, narrative coherence |

## Narrative Structure

| Priority | **[BLOCKING]** |
|----------|----------------|
| **Question** | Procedural events only, or scripted story beats? |
| **Context** | Affects writing scope, localization budget, and replayability. Scripted beats create memorable moments but reduce emergent storytelling. |
| **GDD Reference** | Section 12: Narrative Design |
| **Decision Framework** | Hybrid approach recommendedâ€”scripted milestones with procedural texture |

## Bob Mortality Model

| Priority | **[BLOCKING]** |
|----------|----------------|
| **Question** | Permadeath with save restrictions, or recoverable backups? |
| **Context** | Core to emotional stakes. Permadeath creates tension but frustration risk. Backups reduce stakes but enable riskier play. |
| **GDD Reference** | Section 10: Combat Systems â€” Bob Survivability |
| **Decision Framework** | Consider difficulty settings that offer both models |

## Map Generation

| Priority | **[BLOCKING]** |
|----------|----------------|
| **Question** | Fully procedural, semi-curated, or hand-crafted? |
| **Context** | Affects development time, replayability, and ability to create set-piece moments. |
| **GDD Reference** | Section 1: High Concept & Design Pillars |
| **Decision Framework** | Semi-curated recommended (procedural systems with hand-placed anchor points) |

---

# Temporal Zoom UX

## Zoom Friction

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Should there be any resistance or cost to rapid scale-shifting, or fully fluid? |
| **Context** | Fluid zooming is intuitive but may encourage "zoom spam." Light friction adds intentionality. |
| **GDD Reference** | Section 2: The Temporal Zoom System |
| **Decision Framework** | Playtest both; measure player behavior patterns |

## Multiplayer Time Scale

| Priority | **[BLOCKING]** â€” if multiplayer proceeds |
|----------|------------------------------------------|
| **Question** | In multiplayer, do all players share a time scale, or independent? |
| **Context** | Shared scale creates synchronization challenges; independent scale creates drift and communication issues. |
| **GDD Reference** | Section 2: The Temporal Zoom System â€” Multi-Domain Awareness |
| **Decision Framework** | Shared scale with voting or host control recommended |

## VR Support

| Priority | **[POST-LAUNCH]** |
|----------|-------------------|
| **Question** | Intimate scale is natural for VRâ€”how do higher scales translate? |
| **Context** | VR could be compelling for cockpit gameplay but abstract map views don't translate well. |
| **GDD Reference** | Section 2: The Temporal Zoom System |
| **Decision Framework** | Consider VR as intimate-scale-only mode |

## Zoom Accessibility

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | How to support players who find rapid zooming disorienting? |
| **Context** | Motion sensitivity is common; rapid scale changes can cause discomfort. |
| **GDD Reference** | Section 2: The Temporal Zoom System â€” Visual Atmosphere by Scale |
| **Decision Framework** | Implement transition speed options, snap-to-scale alternative |

---

# Delegation & AI Behavior

## Factional Conflict Severity

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | How severe can inter-Bob disagreements become? |
| **Context** | Light disagreement adds character; severe conflict could fracture player's network permanently. |
| **GDD Reference** | Section 5: AI Behavior System â€” Network Dynamics |
| **Decision Framework** | Cap at "refusal to cooperate" rather than active sabotage unless player-enabled |

## AI Transparency

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | How much should players see of AI decision-making? |
| **Context** | Full transparency reduces emergent surprise; opacity frustrates optimization-focused players. |
| **GDD Reference** | Section 5: AI Behavior System |
| **Decision Framework** | Tiered: summary by default, detailed logs on demand |

---

# Technology Tree

## Tech Trading with Aliens

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Full sharing, partial exchange, or technology theft? |
| **Context** | Affects diplomacy balance and tech tree progression pacing. |
| **GDD Reference** | Section 6: Technology Tree â€” Research Events |
| **Decision Framework** | Partial exchange maintains progression integrity |

## Lost Technology

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Can tech be lost if all Bobs with knowledge are destroyed? |
| **Context** | Creates stakes for Bob survival beyond individual loss; may frustrate if critical tech lost. |
| **GDD Reference** | Section 6: Technology Tree |
| **Decision Framework** | Network-wide tech unlocks persist; local implementations can be lost |

## Specialization Limits

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Should Bobs be locked into research paths, or freely reassignable? |
| **Context** | Locks create identity but reduce flexibility; free reassignment reduces specialization value. |
| **GDD Reference** | Section 6: Technology Tree â€” Research Mechanics |
| **Decision Framework** | Soft specialization: bonuses for consistency, no hard locks |

## Victory Technologies

| Priority | **[BLOCKING]** |
|----------|----------------|
| **Question** | What capstone technologies define each victory condition? |
| **Context** | Determines late-game research focus and victory path clarity. |
| **GDD Reference** | Section 6: Technology Tree â€” Sample Tech Progressions |
| **Decision Framework** | Documented in Section 11; requires validation against balance |

---

# Combat

## Permanent Enemies

| Priority | **[BLOCKING]** |
|----------|----------------|
| **Question** | Are some species always hostile (Others)? |
| **Context** | The Others are designed as existential threat; other permanent enemies reduce diplomatic options. |
| **GDD Reference** | Section 8: Threat Systems â€” The Others |
| **Decision Framework** | Others always hostile; other species should have conditional hostility |

## Betrayal Mechanics

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Can established allies turn hostile? Under what conditions? |
| **Context** | Betrayal creates memorable moments but can feel unfair; requires clear warning systems. |
| **GDD Reference** | Section 7: Alien Contact & Diplomacy â€” Relationship Tracking |
| **Decision Framework** | Allow betrayal with clear relationship degradation warnings |

---

# Diplomacy & Threats

## Galactic Reputation

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Does treatment of one species affect relationships with others? |
| **Context** | Reputation systems add consequence but can cascade unpredictably. |
| **GDD Reference** | Section 7: Alien Contact & Diplomacy |
| **Decision Framework** | Limited reputation spread based on communication between species |

## Uplift Ethics

| Priority | **[POST-LAUNCH]** â€” if Stewardship expansion proceeds |
|----------|---------------------------------------------------|
| **Question** | Are there gameplay consequences for aggressive uplift intervention vs. observation? |
| **Context** | Ethical weight requires mechanical backing; pure flavor reduces impact. |
| **GDD Reference** | Section 16: Future Expansion: Stewardship & Uplift |
| **Decision Framework** | Different outcomes (species traits) based on intervention style |

## Diplomatic Victory Scope

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Is a "federate the galaxy" victory condition desirable? |
| **Context** | Already included as Diplomatic Victory; question is threshold appropriateness. |
| **GDD Reference** | Section 11: Victory & Defeat Conditions â€” Diplomatic Victory |
| **Decision Framework** | Validate 60% threshold through playtesting |

---

# Factory & Production

## Decay and Maintenance

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Should facilities degrade without upkeep? |
| **Context** | Maintenance creates resource sink and strategic choices; adds management overhead. |
| **GDD Reference** | Section 9: Factory & Production |
| **Decision Framework** | Optional setting; default to degradation-free for accessibility |

## Production Disasters

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Random events or purely player-caused failures? |
| **Context** | Random disasters add tension but can feel unfair; player-caused maintains agency. |
| **GDD Reference** | Section 9: Factory & Production |
| **Decision Framework** | Player-caused primary; random as optional difficulty modifier |

## Hostile Environment Construction

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Special mechanics for extreme planets (high radiation, crushing pressure)? |
| **Context** | Adds variety and challenge; requires additional art and design. |
| **GDD Reference** | Section 9: Factory & Production â€” Construction Domains |
| **Decision Framework** | Include 2-3 extreme environment types for variety |

## Alien Factory Integration

| Priority | **[POST-LAUNCH]** |
|----------|-------------------|
| **Question** | Can captured/traded alien facilities be operated or reverse-engineered? |
| **Context** | Interesting strategic option; requires alien-specific art and mechanics. |
| **GDD Reference** | Section 9: Factory & Production |
| **Decision Framework** | Defer to expansion content |

## Aesthetic Customization

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Player choice in facility appearance, or purely functional? |
| **Context** | Customization adds player expression; purely functional reduces art scope. |
| **GDD Reference** | Section 9: Factory & Production |
| **Decision Framework** | Color/accent customization minimum; structural variants as stretch |

---

# Victory & Defeat

## Competitive Scoring

| Priority | **[POST-LAUNCH]** |
|----------|-------------------|
| **Question** | Point-based system for comparing runs? |
| **Context** | Enables leaderboards and speedrunning community; requires balance tuning. |
| **GDD Reference** | Section 11: Victory & Defeat Conditions |
| **Decision Framework** | Add post-launch after victory balance validated |

## Legacy Mechanics

| Priority | **[POST-LAUNCH]** |
|----------|-------------------|
| **Question** | Do completed games affect future playthroughs? |
| **Context** | Meta-progression adds long-term engagement; can reduce fresh-start appeal. |
| **GDD Reference** | Section 11: Victory & Defeat Conditions |
| **Decision Framework** | Cosmetic unlocks only; no mechanical advantages |

## Achievement System

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Unlock cosmetics or bonuses for specific accomplishments? |
| **Context** | Achievements guide exploration of mechanics; bonuses can unbalance. |
| **GDD Reference** | Section 11: Victory & Defeat Conditions |
| **Decision Framework** | Achievements with cosmetic rewards only |

## Asymmetric Victory (Multiplayer)

| Priority | **[BLOCKING]** â€” if multiplayer proceeds |
|----------|------------------------------------------|
| **Question** | In multiplayer, can different players pursue different victory types simultaneously? |
| **Context** | Asymmetric goals create interesting dynamics but complicate balance. |
| **GDD Reference** | Section 11: Victory & Defeat Conditions â€” Victory Configuration |
| **Decision Framework** | Allow asymmetric victory with appropriate game-end triggering |

## Partial Victory

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Recognition for near-victories or significant milestones? |
| **Context** | Reduces frustration of long games that don't complete; validates player effort. |
| **GDD Reference** | Section 11: Victory & Defeat Conditions â€” Victory Progression UI |
| **Decision Framework** | Implement milestone recognition (25%, 50%, 75%) with achievement equivalent |

---

# Narrative

## Voice Acting Scope

| Priority | **[BLOCKING]** |
|----------|----------------|
| **Question** | Full VO, partial (key moments), or text-only? |
| **Context** | Full VO significantly impacts budget and localization; text-only reduces immersion. |
| **GDD Reference** | Section 12: Narrative Design |
| **Decision Framework** | Partial VO (scripted events, first lines) recommended for budget balance |

## Player Dialogue Choices

| Priority | **[BLOCKING]** |
|----------|----------------|
| **Question** | Should players ever choose Bob's responses, or is Bob fully autonomous personality? |
| **Context** | Choices increase agency but fragment narrative; autonomous Bob maintains consistent voice. |
| **GDD Reference** | Section 12: Narrative Design â€” Bob Persona Creation |
| **Decision Framework** | Autonomous personality with player-set persona parameters |

## Cross-Playthrough Continuity

| Priority | **[POST-LAUNCH]** |
|----------|-------------------|
| **Question** | Should rare discovery logs persist across saves? |
| **Context** | Encourages exploration but reduces replay discovery; could unlock "gallery" mode. |
| **GDD Reference** | Section 12: Narrative Design â€” Event Architecture |
| **Decision Framework** | Separate discovery log that persists; in-game discovery fresh each run |

## Mod Support

| Priority | **[POST-LAUNCH]** |
|----------|-------------------|
| **Question** | Open narrative systems for community content? |
| **Context** | Extends game life but requires API development and moderation consideration. |
| **GDD Reference** | Section 12: Narrative Design |
| **Decision Framework** | Design with moddability in mind; official support post-launch |

## Canonical Species

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Include book-specific species (Deltans, Pav) as guaranteed encounters, or all procedural? |
| **Context** | Canonical species reward book fans but reduce procedural variety. |
| **GDD Reference** | Section 7: Alien Contact & Diplomacy â€” Species Archetypes |
| **Decision Framework** | Option: "Bobiverse Canon" toggle for guaranteed canonical species |

---

# Audio/Visual

## Voice Acting Scope (Technical)

| Priority | **[BLOCKING]** |
|----------|----------------|
| **Question** | Full VO for all Bob lines, or text with occasional voiced moments? |
| **Context** | Technical consideration separate from narrativeâ€”affects audio budget and file size. |
| **GDD Reference** | Section 13: Audio/Visual Direction |
| **Decision Framework** | Align with narrative decision; plan for partial VO pipeline |

## Audio Accessibility

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Audio description for visually impaired players? Subtitle customization depth? |
| **Context** | Accessibility requirement for broader audience; requires dedicated development. |
| **GDD Reference** | Section 13: Audio/Visual Direction |
| **Decision Framework** | Full subtitle customization minimum; audio description as stretch goal |

## Music Licensing

| Priority | **[BLOCKING]** |
|----------|----------------|
| **Question** | Original score throughout, or licensed tracks for specific moments? |
| **Context** | Original enables streaming without DMCA issues; licensed adds recognition. |
| **GDD Reference** | Section 13: Audio/Visual Direction â€” Musical Influences |
| **Decision Framework** | Original score strongly recommended for streaming compatibility |

## Regional Audio Themes

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Should different galactic regions have distinct musical identities? |
| **Context** | Adds navigational audio cues and variety; increases composition scope. |
| **GDD Reference** | Section 13: Audio/Visual Direction â€” Dynamic Music System |
| **Decision Framework** | 3-5 regional themes recommended; procedural variation within |

## Player Music Integration

| Priority | **[POST-LAUNCH]** |
|----------|-------------------|
| **Question** | Allow player music libraries for ambient exploration? |
| **Context** | Personalization feature; requires audio ducking and integration work. |
| **GDD Reference** | Section 13: Audio/Visual Direction |
| **Decision Framework** | Post-launch feature; design ambient layer to support replacement |

## Leitmotif System

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Should individual Bobs or Bob lineages develop recognizable themes? |
| **Context** | Adds emotional attachment to specific Bobs; requires procedural music variation. |
| **GDD Reference** | Section 13: Audio/Visual Direction â€” Intent-Driven Progressive Music |
| **Decision Framework** | Lineage themes (3-5 variations) rather than individual Bob themes |

## Silence as Tool

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | How much deliberate silence should punctuate the score, particularly at galactic scale? |
| **Context** | Silence reinforces vastness but can feel like missing content. |
| **GDD Reference** | Section 13: Audio/Visual Direction â€” Scale-Reflective Audio System |
| **Decision Framework** | Deliberate silence at galactic scale; ambient bed always present elsewhere |

## Diegetic Music Integration

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Should certain music elements be positioned as "Bob is playing this" versus pure score? |
| **Context** | Adds personality and narrative texture; requires additional composition. |
| **GDD Reference** | Section 13: Audio/Visual Direction |
| **Decision Framework** | Optional "Bob's Playlist" feature for ambient exploration |

---

# Onboarding & Tutorial

## Tutorial Save Independence

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Should tutorial progress save independently from main game? |
| **Context** | Independent saves allow fresh-start replays; linked saves maintain progression context. |
| **GDD Reference** | Section 14: Onboarding & Tutorial Experience â€” Skip and Resume System |
| **Decision Framework** | Independent save recommended for clean chapter selection |

## Tutorial Difficulty

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Should tutorial combat be easier than main game, or representative? |
| **Context** | Easier reduces frustration but creates false expectations; representative can overwhelm. |
| **GDD Reference** | Section 14: Onboarding & Tutorial Experience â€” Chapter 8: Vigilance |
| **Decision Framework** | Slightly easier with clear "training mode" framing |

## Multiplayer Tutorial

| Priority | **[BLOCKING]** â€” if multiplayer proceeds |
|----------|------------------------------------------|
| **Question** | Separate cooperative tutorial, or single-player only? |
| **Context** | Coop tutorial requires additional design; single-player may not prepare for MP dynamics. |
| **GDD Reference** | Section 14: Onboarding & Tutorial Experience |
| **Decision Framework** | Single-player tutorial with MP-specific tips layer if multiplayer proceeds |

## Tutorial Rewards

| Priority | **[SHIP]** |
|----------|------------|
| **Question** | Cosmetic unlocks for completing all chapters? |
| **Context** | Rewards incentivize completion; may feel like busywork for experienced players. |
| **GDD Reference** | Section 14: Onboarding & Tutorial Experience |
| **Decision Framework** | Single cosmetic reward for full completion; no chapter-by-chapter rewards |

## Tutorial Speedrun Mode

| Priority | **[POST-LAUNCH]** |
|----------|-------------------|
| **Question** | Option to accelerate tutorial for experienced players replaying? |
| **Context** | QoL for replay; requires skip-safe tutorial design. |
| **GDD Reference** | Section 14: Onboarding & Tutorial Experience â€” Skip and Resume System |
| **Decision Framework** | Already supported via chapter unlock; formal speedrun mode post-launch |

---

# Decision Priority Summary

## Must Resolve Before Vertical Slice [BLOCKING]

1. Multiplayer architecture (cooperative vs. competitive)
2. Narrative structure (procedural vs. scripted balance)
3. Bob mortality model
4. Map generation approach
5. Multiplayer time scale (if applicable)
6. Victory technologies definition
7. Permanent enemies design
8. Asymmetric victory in multiplayer (if applicable)
9. Voice acting scope
10. Player dialogue choices
11. Music licensing approach
12. Multiplayer tutorial approach (if applicable)

## Resolve Before Ship [SHIP]

All questions not marked [BLOCKING] or [POST-LAUNCH]

## Can Defer to Post-Launch [POST-LAUNCH]

1. VR support
2. Uplift ethics mechanics
3. Alien factory integration
4. Competitive scoring system
5. Legacy mechanics
6. Cross-playthrough continuity
7. Mod support
8. Player music integration
9. Tutorial speedrun mode

---

*This document should be reviewed alongside the main GDD and updated as decisions are made.*
