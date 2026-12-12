# Planet Lab northstars and visual evidence

**Earth observation supplies the physical cues. SpaceEngine, Star Citizen and The Expanse supply traversal and presentation references.** Attractive procedural noise is insufficient evidence of geology, weather, scale or performance.

This reference pass was performed by an independent research agent on 2026-09-09. Four original NASA/NOAA files were downloaded for local source inspection. Their dimensions were read from the image files; all four downscaled overviews and the six native crops below were actually viewed. This establishes inspection of the overview and selected regions, not exhaustive inspection of every source pixel. No prototype capture had been supplied at the time this document was written. No visual pass verdict for the generator is implied.

## Primary image references

| ID | Source and verified original | Pixel dimensions | Assessment purpose and limits |
|---|---|---|---|
| N1 | [NASA Goddard Blue Marble 2012 original page](https://www.flickr.com/photos/gsfc/6760135001/sizes/o/) · [original JPEG](https://live.staticflickr.com/7151/6760135001_14c59a1490_o.jpg) | 8000 × 8000 | Continental/cloud proportions, muted land palette, shallow shelves. This is a composite; its silhouette is not independent proof of atmosphere thickness or camera perspective. |
| N2 | [NASA STS039-610-37 metadata](https://eol.jsc.nasa.gov/searchphotos/photo.pl?frame=37&mission=STS039&roll=610) · [original JPEG](https://eol.jsc.nasa.gov/DatabaseImages/ISD/highres/STS039/STS039-610-37.JPG) | 5700 × 6000 | Actual atmospheric horizon at 252 km spacecraft altitude, 250 mm focal length. The film frame is vertically oriented; the selected crop is rotated losslessly for reading. Useful for layering, not arbitrary halo-width thresholds. |
| N3 | [NASA SVS 2023 night lights](https://svs.gsfc.nasa.gov/5475/) · [original PNG](https://svs.gsfc.nasa.gov/vis/a000000/a005400/a005475/nightlights_KSC_SOS_stills.00281.png) | 3840 × 2160 | Concentrated and connected settlement geography. This is an averaged-data globe visualization with background and labels, not a simultaneous night photograph. Do not copy its stars, exposed terrain brightness or label as physical evidence. |
| N4 | [NOAA GOES-19 image directory](https://cdn.star.nesdis.noaa.gov/GOES19/ABI/FD/GEOCOLOR/) · [2026-09-08 17:00 UTC original JPEG](https://cdn.star.nesdis.noaa.gov/GOES19/ABI/FD/GEOCOLOR/20262511700_GOES19-ABI-FD-GEOCOLOR-10848x10848.jpg) | 10848 × 10848 | Daylight cloud fronts, clear regions, cellular fields, variation in opacity and scale. NOAA GeoColor approximates daytime visible color using a simulated green channel. Nighttime is an infrared composite with static lights, so use this daylight frame for morphology. |

Credit N1: NASA/NOAA/GSFC/Suomi NPP/VIIRS. Credit N2: NASA/JSC Earth Science and Remote Sensing. Credit N3: NASA's Scientific Visualization Studio, using Black Marble data. Credit N4: CIRA/NOAA. [NOAA GeoColor interpretation](https://www.star.nesdis.noaa.gov/goes/fulldisk_band.php?band=GEOCOLOR&dim=1&length=48&refresh=true&sat=G16) explains the day/night distinction.

The full originals are held only for local inspection in `/private/tmp/planet-lab-northstars/`; they are not runtime textures and are not generated-world assets. Their original URLs above are the durable references. A rolling NOAA image URL can disappear as its live cache expires; the local checksum records exactly which frame was inspected.

## What was actually seen

**Cloud structure, N1 and N4.** The Gulf crop contains dense fields of tiny cells, larger merged clusters, long narrow streaks, and substantial connected regions of clear water. The North Atlantic crop has feathered cloud edges aligned along broad fronts. The Pacific crop contains much larger opaque cloud bodies surrounded by finer cells, with readable shaded relief inside the bodies. These are several shape regimes, not one noise function with a different threshold. At the globe scale the cloud bodies do not form a thick shell visibly inflated above the planet.

**Water, N1.** The Florida/Cuba crop shows localized turquoise shelves of irregular width and complexity against deep blue water. Shelf color does not form a uniform outline around all land. Color variation also reflects suspended material and other optical properties, so an elevation-to-color ramp alone is not a general ocean model. Deep-basin mountains and trenches do not appear as exposed relief in this beauty image.

**Atmosphere, N2.** A narrow warm layer lies near the dark horizon, with a broader graded blue region above it, fading into darkness. The feature is stratified and soft, with different vertical color profiles. Its apparent width depends on the telephoto framing, so do not transfer a raw pixel width to a different view. The correct comparison matches camera altitude, field of view and solar geometry.

**Settlement geography, N3.** India and east Asia show fine branching corridors connecting concentrated bright centers, plus regional variation in density. The Himalaya/Tibet region has a large dark interruption between highly populated areas. Coastlines host many lights but do not form continuous illuminated contour lines. Most ocean and mountain terrain remains dark. An inhabited world needs this uneven hierarchy and geographic restraint.

## Native crop evidence

All crop rectangles use original-image pixel coordinates `(left, top, right, bottom)`, with right/bottom exclusive. Crops were saved without resampling or color edits. The horizon alone was rotated 90° counterclockwise after cropping. These are local analysis artifacts; they are not new reference originals.

| Source | Crop rectangle | Native output | Local evidence path |
|---|---|---|---|
| N1 | (4350, 2750, 5450, 3850) | 1100 × 1100 | `/private/tmp/planet-lab-northstars/crop-blue-marble-cloud-structure.png` |
| N1 | (5150, 2600, 6250, 3700) | 1100 × 1100 | `/private/tmp/planet-lab-northstars/crop-blue-marble-shallow-shelf.png` |
| N2 | (2600, 2200, 3800, 3400), rotated 90° | 1200 × 1200 | `/private/tmp/planet-lab-northstars/crop-STS039-sunrise-layers.png` |
| N3 | (1450, 280, 2450, 1080) | 1000 × 800 | `/private/tmp/planet-lab-northstars/crop-nightlights-india-connected-geography.png` |
| N4 | (5550, 1200, 6750, 2400) | 1200 × 1200 | `/private/tmp/planet-lab-northstars/crop-GOES19-atlantic-frontal-clouds.png` |
| N4 | (2650, 6500, 3850, 7700) | 1200 × 1200 | `/private/tmp/planet-lab-northstars/crop-GOES19-pacific-cellular-clouds.png` |

Dimension/checksum record: `/private/tmp/planet-lab-northstars/dimension-manifest.json`. Crop provenance: `/private/tmp/planet-lab-northstars/crop-manifest.json`.

| Original local filename | SHA-256 |
|---|---|
| `NASA-blue-marble-2012-original.jpg` | `55924f1759c591b72cf8849d345e5a1ea410302df1050c21beb3dd793ccba27c` |
| `NASA-STS039-610-37-original.jpg` | `f783bfb434b64baebc050990a708289be0dcaa8b143b260035cee46fde9584ef` |
| `NASA-nightlights-2023-original.png` | `0c81c28faba96e7b690848364eb9c1b644d03512494f8cedf124e1936c7a73c7` |
| `NOAA-GOES19-geocolor-day-original.jpg` | `092ce0261dbb743b4e4c548344e1f27dced214403f47996ce60e3a18b619f838` |

## Other agency sources

- [NASA Blue Marble Next Generation current portal](https://science.nasa.gov/earth/earth-observatory/blue-marble-next-generation/base-map/) offers monthly 21600 × 10800 global maps and 500 m tiles. [July original global JPEG](https://assets.science.nasa.gov/content/dam/science/esd/eo/images/bmng/bmng-base/july/world.200407.3x21600x10800.jpg). Use for seasonal land/ice variation; not downloaded or visually inspected in this pass.
- [ESA Horizons lightning and aurora time-lapse](https://www.esa.int/esatv/Videos/2018/06/Horizons_mission_time-lapse_Lightning_flashes_and_aurora) has a [96 MB source MP4](https://dlmultimedia.esa.int/download/public/videos/2018/06/048/orig-1806_048_AR_EN.mp4) and an official 4K tag. The actual stream dimensions and frames have not yet been inspected. It is a time-lapse, so its playback cannot establish real-time flash frequency. [ESA's explanation](https://www.esa.int/Science_Exploration/Human_and_Robotic_Exploration/Lightning_in_a_camera_from_above) identifies frequent intercloud lightning; the renderer should emphasize illumination within clouds.
- [ESA sunrise-limb original page](https://www.esa.int/ESA_Multimedia/Images/2009/04/Earth_s_limb_prior_to_sunrise_as_seen_from_the_ISS) provides a 156.8 MB original TIFF. Pixel dimensions and the actual TIFF were not inspected in this pass.
- [JAXA Himawari monitor](https://www.eorc.jaxa.jp/ptree/index.html) and [guide](https://www.eorc.jaxa.jp/ptree/userguide.html) provide Asia-Pacific weather evolution independent of the Americas. [JAXA instrument summary](https://global.jaxa.jp/projects/sat/alos2/pdf/daichi2_jaxas_useful.pdf) lists 10-minute full-disk observations and band-dependent 0.5–2 km sampling. No original frame downloaded or inspected here.
- [NOAA ETOPO 2022](https://www.ncei.noaa.gov/products/etopo-global-relief-model) provides topography/bathymetry at 15-arcsecond sampling, with ice-surface and bedrock variants. Use its [original data directory](https://www.ngdc.noaa.gov/mgg/global/relief/ETOPO2022/data/15s/15s_surface_elev_gtif/) for terrain statistics and coastal-depth comparisons. Data are not a visible ocean-color reference.

Old Visible Earth Black Marble result pages remain indexed with high-resolution dimensions but currently redirect to the general NASA Earth Observatory page. This document uses the verified SVS source instead of treating a stale search result as a working original.

## Entertainment references

These official sources have been verified as references, but their video pixels have not been inspected in this pass. Do not report that the renderer has matched them.

- [Star Citizen: CitizenCon 2954, Brave New Worlds](https://www.youtube.com/watch?v=wYvPpQ25XGc), official channel. Planets start at 02:40; light at 58:10; dynamic weather at 1:13:40. [Official recap](https://robertsspaceindustries.com/en/comm-link/citcon-featured-content/20262-CitizenCon-2954-Recap) confirms Genesis coverage. Use for connected planet systems and traversal. Verify the available high-resolution stream in the player before using captures; third-party uploads are not substitutes for the official source.
- [SpaceEngine landscapes](https://spaceengine.org/universe/landscapes) and [planet-authoring manual](https://spaceengine.org/manual/making-addons/creating-a-planet/) establish separate terrain, ocean, cloud and night-emission layers and seamless traversal. Its [water-rendering changelog](https://spaceengine.org/news/blog230424/) records shoreline, atmosphere and submerged-terrain artifacts. In particular, deep trenches being visible from space were a defect, not a desired bathymetry effect.
- [The Expanse, Rocket Science VFX retrospective](https://www.rsvfx.com/rsvfx-delivers-over-2000-cg-heavy-vfx-shots-over-epic-six-season-run-on-the-expanse-a-retrospective/) contains the original vendor's reel. Use for planetary composition, scale and restrained exposure. The vendor identifies Maya and Redshift; do not infer a real-time frame budget from this work.

## Scientific anchors

[Procedural Tectonic Planets, Cortial et al. 2019](https://onlinelibrary.wiley.com/doi/10.1111/cgf.13614) models major effects of plate motion and collision procedurally. [Uplift and fluvial erosion, Cordonnier et al. 2016](https://onlinelibrary.wiley.com/doi/10.1111/cgf.12820) combines uplift and stream-power erosion through drainage structure. These support a reduced geological model; neither justifies calling an unrelated noise field a validated tectonic simulation.

## Adversarial rejection criteria

These are proposed inspection criteria derived from the references, not automatic scores or claims that a build has passed.

| Feature | Reject when | Required evidence |
|---|---|---|
| Geology | Uniform roughness, unrelated mountain ridges, island arcs without plate context, drainage climbing terrain, every plate edge drawn as a ridge. | Plate-velocity/boundary diagnostic; numeric height/depth checks; regional relief views. A beauty image alone cannot validate the mechanism. |
| Water | Deep trenches visible as exposed relief, a uniform cyan coastline stroke, detached water surface, inconsistent shorelines across altitude. | Beauty and bathymetry modes at the same pose; descent through a named coastline. |
| Atmosphere | An equally thick neon outline around all hemispheres, abrupt exterior/interior switch, horizon brightness unrelated to sunlight. | Fixed altitude, sun and field-of-view samples; actual low-orbit photo comparison. |
| Clouds | One global cotton/granite texture; a visible inflated shell; no large clear regions; no directional fronts; clouds vanish when entered. | Globe, cloud-level and inside-cloud captures; matching short motion sequence. |
| Night lights | Evenly spaced dots, illuminated oceans/high peaks, continuous coast contours, equally bright cities, lights unaffected by cloud cover. | Stable night pose; inhabited off/on; close native crop showing centers, corridors and dark gaps. |
| Lightning | Global synchronized pulses, persistent bolts, flashes outside storm clouds, emission pasted above cloud rather than illuminating volume. | Timestamped night-storm frames or video; flash age and storm placement diagnostics. |
| Insertion | Coastline/landmark changes, sea-level or cloud-altitude jump, unrelated terrain replacing globe, unstable surface clearance. | One uninterrupted descending and ascending camera path with physical altitude and landmark continuity. |
| Scale | Huge orbital mountains or inflated cloud thickness, apparent horizon inconsistent with physical radius/altitude. | Explicit planet radius and camera position; consistent geometry through the same path. |
| Performance | Only a stationary FPS number, hidden dynamic resolution, stalls on first descent, growing unbounded memory. | Device, viewport, render resolution, cold/warm paths, p50/p95/p99 frame times and worst stall. |

## Comparison protocol

Capture clean frames at orbit, limb, night, cloud level and surface. Record seed, physical radius, altitude, sun direction, weather time, viewport, internal resolution and quality. Compare reference and build at similar apparent scale; also inspect native crops so thumbnail presentation cannot hide texture repetition or speckle. Do not compare arbitrary pixel colors across unmatched exposure, phase and satellite products.

Use an independent reviewer to list concrete mismatches and save its findings alongside the captures. Keep measured facts separate from perceptual judgments. Passing a numeric check cannot close a visual failure, and a pleasing still cannot close weather motion or continuous-insertion requirements. The engine decision and native alternatives are documented in [ENGINE-DECISION.md](ENGINE-DECISION.md).
