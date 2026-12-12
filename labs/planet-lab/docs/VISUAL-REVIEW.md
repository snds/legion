# Independent visual review

**Verdict: improved working prototype; the requested visual and physical standard is not met.** The orbital view is substantially more legible than the first iteration. The recorded insertion reaches measured ground clearance, and the inhabited switch visibly removes settlement emission. Close inspection still exposes large stair-step terrain/coast boundaries, severe fine-detail aliasing during descent, repeated city-cluster shapes, and insufficient cloud and surface structure. High-quality 1920 × 1080 performance also misses the 16.7 ms target in several poses. These are open failures, not a qualified visual pass.

Reviewer: independent northstar research agent, 2026-09-09 local / 2026-09-10 UTC. No renderer files were edited by this reviewer. **The current authoritative packet is `evidence/revision-2/`**, reviewed below. The earlier `evidence/final/` packet is preserved as the reproducible prior iteration; despite its directory name, it does not signify acceptance. Sections after the current delta describe that earlier packet.

## Revision 2 — current delta review

The [revision 2 report](../evidence/revision-2/report.json) is dated `2026-09-10T03:28:58.465Z`. Actually viewed at native 1920 × 1080: [orbit](../evidence/revision-2/orbit-1920.png), [limb](../evidence/revision-2/limb-1920.png), [night](../evidence/revision-2/night-1920.png), [weather](../evidence/revision-2/weather-1920.png), [surface](../evidence/revision-2/surface-1920.png), [descent 08](../evidence/revision-2/descent-08.png) and [descent 12](../evidence/revision-2/descent-12.png). Two further native crops were created and viewed at `/private/tmp/planet-lab-northstars/revision2-descent-12.png` from `(850,170,1750,870)` and `/private/tmp/planet-lab-northstars/revision2-surface-1920.png` from `(1000,230,1900,900)`. The [new insertion recording](../evidence/revision-2/descent-1920.webm) exists; this delta review uses the supplied PNG samples, not full video playback.

**The exact surface preset is visibly cleaner.** Dense dotted interference on the distant slope is reduced, and the foreground looks more coherent in the still. The broad near-planar landform, weak intermediate relief, and coarse abrupt teal transition remain. This is a filtering/detail improvement, not surface acceptance.

**The descent failures persist.** Revision 2 sample 12 shows prominent parallel contour-like bands along the green/pale slope, finer moiré toward the lower right, and an abrupt vertical/horizontal field join near the upper center. Sample 08 still shows unmistakable large staircase coast boundaries and regular straight color-field terminations. Its displayed altitude is 490 km, versus 160 km in the earlier sample 08; sample 12 is 16.3 km, versus 8.57 km earlier. These filename-matched samples are not pose-matched, so no numerical or causal before/after quality claim is made from them. Both recordings expose the same classes of defects.

Orbit, limb and night preserve their previous strengths and unresolved weaknesses: readable dark oceans; a thin atmospheric edge; insufficient cloud-family organization; sparse but repetitively shaped settlement clusters; visible crescent banding. The weather view still exposes large geometric field boundaries and flattened cloud forms. Lightning now has the failed diagnostic assessment below; physically accurate weather evolution remains unverified. The reference-resolution limitations below apply unchanged to this delta.

### Lightning diagnostic — visual fail

The native 1920 × 1080 [peak](../evidence/lightning/peak.png) and [quiet](../evidence/lightning/quiet.png) images were actually viewed, and the [diagnostic report](../evidence/lightning/report.json) was read. The selected generated storm cell has convection 1 and is viewed at 25 km on the night side. The peak frame changes the nearly black view into a very dim blue-gray region with a broad, nearly straight slanted boundary. There is no convincing localized source diffused through identifiable cloud structure. It reads as illumination of a coarse field region. **This fails the requested lightning-behind-cloud appearance.**

The report records a brightness pulse around 1.35 seconds, but explicitly notes that visual advection also advances while the weather field is frozen; the difference alone does not isolate lightning. The paired stills establish an appearance failure, not a validated flash waveform. Higher frame-rate, fixed-camera footage and actual high-resolution agency lightning video inspection are still needed to judge duration, spatial spread, occlusion and exposure. The original ESA video has not been viewed at its source resolution, so no pixel-level ESA match is claimed.

### Revision 2 timing evidence

Reported revision 2 high-quality internal resolution is 1920 × 1080 on the same listed M3 Max device:

| Pose | Reported p95 frame time | Samples |
| --- | ---: | ---: |
| Orbit | 9.7 ms | 429 |
| Limb | 9.9 ms | 428 |
| Night | 21.3 ms | 311 |
| Weather | 10.0 ms | 429 |
| Surface | 17.9 ms | 367 |

Night and surface still exceed 16.7 ms. The descent summary reports p95 20.7 ms and p99 38.4 ms with 600 samples. Sampling conditions were not controlled between revisions, so lower numbers do not establish that the code changes caused a particular speedup. Performance remains uncertified. All seven reported integration checks pass; minimum sampled clearance remains 8 m and simulated weather reaches 5.2 hours. Those checks retain the narrow meanings described below and do not validate physical fidelity.

Current evidence SHA-256 fingerprints:

```text
orbit-1920.png       3a03673c0bb05b79006ce529d2fc06c9a78e5320a59a8f7507d4517123f11a02
limb-1920.png        37dfd7a618f10d1a368c384759901c5f9249ca9ce1c8e6d852e2f863afc72af3
night-1920.png       933a3bbb611c37154d752439b72a95da96c0d964407612b0a7ae5c17b8e5d11e
weather-1920.png     c9810fac4c2bbcd57f0b1e59aade967f40377b1769c6f857b307b8eeff7b818e
surface-1920.png     c0807c460a6903fc0fa37e4552be63da6ef4c4514e2bcb25ac6c93c93e2d91a8
descent-08.png       9284be60fc5dbe293d83dac1075ad0f5479c7a8f979dfa6570fc6b883ad5de18
descent-12.png       d5702b8c64224265b7e9335826e0e1ab9efed3143fe167d97d9deb1c796b3fde
report.json         30dcccb79802e3ce17a4b08420725f458d759f438d4f9d1d5f5d71c45d500582
```

## Preserved earlier packet — `evidence/final/`

The remainder of this document records the prior packet dated `2026-09-10T03:18:04.177Z`, including its original observations, timings and fingerprints. Use the revision 2 delta above for the current verdict.

## Evidence and limits

Actually viewed at original pixel resolution: [orbit](../evidence/final/orbit-1920.png), [limb](../evidence/final/limb-1920.png), [night](../evidence/final/night-1920.png), [weather](../evidence/final/weather-1920.png), [surface](../evidence/final/surface-1920.png), the [lights-on](../evidence/final/night-lights-on.png) / [lights-off](../evidence/final/night-lights-off.png) pair, and descent samples `04`, `08`, `12`, `15`, `20`, `25`. Each image is 1920 × 1080. The sampled sequence is from [the recorded insertion](../evidence/final/descent-1920.webm); the reviewer inspected its supplied PNG samples, **not every video frame or real-time playback**. Smoothness, temporal flicker and pop-free traversal are therefore not certified. [report.json](../evidence/final/report.json) was read as instrumentation evidence, separate from visual judgment.

Four agency originals were downloaded for source inspection and had their dimensions independently checked: NASA Blue Marble 8000 × 8000; NASA STS039 horizon 5700 × 6000; NASA night-light visualization 3840 × 2160; NOAA daytime GeoColor 10848 × 10848. Their overviews and six native, unscaled detail crops were actually viewed. Original URLs, hashes, crop coordinates and interpretation limits are in [NORTHSTAR.md](NORTHSTAR.md). This is not a claim that every pixel of every original was examined. The Expanse, Star Citizen, SpaceEngine, ESA lightning and JAXA sources informed research, but their original high-resolution video/image pixels were **not all actually reviewed**. No visual equivalence with those productions is claimed.

Additional native 1:1 renderer crops were created and viewed without rescaling:

| Temporary inspection file | Source and crop rectangle `(left, top, right, bottom)` |
| --- | --- |
| `/private/tmp/planet-lab-northstars/final-descent08-staircase-native.png` | `descent-08.png`, `(1080,180,1880,880)` |
| `/private/tmp/planet-lab-northstars/final-descent12-ripples-native.png` | `descent-12.png`, `(850,170,1750,870)` |
| `/private/tmp/planet-lab-northstars/final-night-settlements-native.png` | `night-lights-on.png`, `(950,100,1500,800)` |
| `/private/tmp/planet-lab-northstars/final-surface-detail-native.png` | `surface-1920.png`, `(1000,230,1900,900)` |

These temporary files support inspection; the repository captures are the durable evidence.

## Improvements established by the pixels

The orbit now has deep navy water, distinguishable green/tan terrain and white highlands. The earlier pervasive pale-blue wash is reduced. Cloud grain is less dominant at full-disk scale. The limb offers a narrow blue outer edge and warm grazing light rather than a thick uniform neon halo. These improvements make geographic structure readable.

Night emission is sparse, grouped on visible land and connected in several regions, with broad dark spaces. The on/off pair visibly removes those light clusters; the report independently counts 15,231 changed pixels, all brighter with inhabitants enabled. This supports the switch's function. It does not establish that every settlement location, road or cloud-occlusion interaction is plausible.

The surface now has a visible slope, material variation and foreground detail. It is an improvement over the nearly blank initial plane. Descent samples retain the same broad landform and approach it across scale; recorded clearance reaches 8 m. These observations establish useful functionality, but the defects below prevent a convincing insertion experience.

## Open failures, in correction order

### 1. Regional terrain and coast boundaries break into large blocks

[Descent at about 160 km](../evidence/final/descent-08.png) is the strongest failure frame. The right-hand boundary forms large steps with straight horizontal runs and repeated rounded corners. Color/height-like fields also terminate at straight joins across the land. These remain visible in the native crop and cannot be dismissed as a thumbnail artifact. The [20 km weather pose](../evidence/final/weather-1920.png) and [8.57 km descent sample](../evidence/final/descent-12.png) reveal related abrupt field boundaries. Their exact implementation cause was not isolated by this visual review.

This is a blocking regional-detail problem. The [NASA shallow-water crop](https://www.flickr.com/photos/gsfc/6760135001/sizes/o/) shows irregular, geographically localized shallow coloration; it does not justify a repetitive cyan outline or large regular steps. Resolve macro-field sampling/interpolation and continuity across patches before adding smaller detail. A successful retest must preserve recognizable irregular coastline and terrain across the entire same descent, including native views near 160 km, 20 km and 8 km. Increasing noise alone will not hide these silhouettes.

### 2. Terrain detail aliases strongly and fails to communicate ground scale

[Descent sample 12](../evidence/final/descent-12.png) has dense curved parallel ripples and dotted interference patterns across most of the visible pale slope. [Sample 15](../evidence/final/descent-15.png) retains repetitive banding. The final surface frame has less dominant rippling but still combines fine repeated grain with an almost planar foreground and little meaningful intermediate relief. Filtering and precision require attention before more high-frequency texture is added. Pixel evidence establishes the artifact; it does not by itself prove a specific shader cause.

The landing point is **4.716 km above sea level and 8 m above generated ground**, according to the report. The pale slope must not be described as a beach merely from its color. The image lacks convincing nearby material-scale structure, regional erosion and strong parallax cues. Surface acceptance needs geometry or equivalent displacement that changes nearby silhouettes, material variation at documented physical scales, a slow lateral flyover, and a second reproducible landing site. A ground-level agency terrain reference was not inspected here, so this is an artifact/scale assessment, not a claimed photographic match to a particular landscape.

### 3. Cloud organization and vertical structure remain weak

The full globe is less speckled, but clouds still read primarily as soft fragmented puffs and smears. Large clear regions exist; convincing directional fronts, fine cellular fields, thin sheared cloud and deep convection are not clearly differentiated. The native [NOAA daytime source](https://cdn.star.nesdis.noaa.gov/GOES19/ABI/FD/GEOCOLOR/20262511700_GOES19-ABI-FD-GEOCOLOR-10848x10848.jpg) exhibits distinct structures at several scales, with directionally related filaments and merged bodies. The current cloud imagery lacks comparable organization.

The weather pose is above much of the cloud layer and shows broad flattened patches; it is a weak test of internal volume structure. The sampled descent does not establish a convincing passage through a dense cloud body. Weather counters advance from 0 to 5.4 simulated hours during the recording, proving model updates were scheduled. The five pose stills themselves report zero weather steps. Neither fact validates weather dynamics against observed evolution. Add a fixed-camera time sequence, a side-lit convective system and an intentional cloud crossing. **Lightning location, cloud diffusion/occlusion, brightness and timing remain visually unverified.**

### 4. City morphology is too repetitive; atmosphere has visible bands

The night image avoids uniform global speckle, but several bright regions repeat a circular or rosette-shaped cluster filled with similarly scaled particles. Long, thin connectors join some clusters with few intermediate branches. The [NASA night visualization](https://svs.gsfc.nasa.gov/5475/) crop contains a hierarchy of bright cores, dim satellite settlements and branching corridors shaped by geography. Its global average radiance is not a demand to copy Earth's population density or exposure. The remaining failure is repeated morphology and weak network hierarchy, not simply too few lights.

In the clean night pair, the illuminated crescent also exposes discrete concentric atmosphere bands, particularly across the lower arc. Reduce visible integration/color quantization and retest under a fixed exposure. The [NASA STS039 horizon](https://eol.jsc.nasa.gov/searchphotos/photo.pl?frame=37&mission=STS039&roll=610) supports thin layered atmospheric structure, but its 250 mm framing, 252 km altitude and sunrise geometry prevent a universal pixel-width or color match. The current daylight limb is an improvement, not a quantitatively validated scattering result.

## Performance and scientific claims

Reported high-quality internal resolution: 1920 × 1080, browser `151.0.7922.34`, Apple M3 Max with 30 GPU cores. These are per-pose recorded frame-time statistics, not a cross-device certification.

| Pose | Reported p95 frame time | Samples |
| --- | ---: | ---: |
| Orbit | 16.7 ms | 374 |
| Limb | 9.1 ms | 429 |
| Night | 31.9 ms | 230 |
| Weather | 24.4 ms | 318 |
| Surface | 55.6 ms | 144 |

Night, weather and surface exceed 16.7 ms; orbit is at the boundary to reported precision. The descent summary reports p95 26.5 ms and p99 124.2 ms with 600 samples. Its summary window has not been independently audited here, so it must not be presented as a worst-case guarantee for the entire recording. Separate balanced/performance measurements cannot retroactively certify these high-quality pixels.

The report records no errors, an 8 m minimum sampled clearance, reproducible sampled geology after seed restoration, and changed geology with another seed. Those are useful automated checks. **Tectonic correctness, plate-history evolution, drainage/erosion consistency, bathymetric accuracy, physical weather fidelity, all-location collision safety and cold-cache seamless insertion remain unvalidated.** A diagnostic color layer or deterministic field is not sufficient scientific validation.

## Historical first iteration

The original 1600 × 1000 review found a pale ocean/air wash, granular homogeneous clouds and an almost featureless olive surface. It proposed correcting air exposure, filtering unresolved noise and adding physically scaled terrain structure. Those notes are retained here only as historical observations. The files named `orbit-v1.png`, `orbit-no-clouds-v1.png` and `surface-v1.png` were overwritten during early iteration; they no longer preserve the exact reviewed baseline. No reproducible pixel-difference claim is made against them, and the old line-specific shader suggestions are not treated as current defects. The preserved `evidence/final/` captures above are authoritative for this review.

## Evidence fingerprints

SHA-256 values identify the reviewed packet and expose accidental replacement:

```text
orbit-1920.png       3c8d99970c8c536d4443329ce119ef01072819ce7cf5a3dda3ae42b5185292f7
limb-1920.png        d41b4d0466a7c8c97910190c0eae3e56eb382c793e5781280d84197f00484688
night-1920.png       c6c782bc8a3f40abf54c19e06c69830f1606a581cec6067ada0c6c14de16dfc2
weather-1920.png     8eca816450338984e6619c617fbd6bc7d70606cf804b743c6caa4f8961cca4c1
surface-1920.png     d3334c90dec8a01a30c83f00ca1cec7f1901e6e65f50956829ea4cbbe2116dde
descent-08.png       eb569897c5bf07c0bc63bfad5b8fe1c0d90b418a9fade37a4cb016f89ada988c
descent-12.png       faa54a8db3b59724bb62111f62ef553d0ba86fc5dbc6f8a5c39f538d8afd751b
descent-1920.webm    8369291d2eef538b240008dc50f5e7eddbe14c7c0b81b08b3f3cacfbd4b1de41
report.json         18e76440be7ca062d22ca30e16ab92ad8068322dfe58ab3c08071e58149a58f9
```
