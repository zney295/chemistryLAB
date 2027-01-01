# Modern lab visual upgrade

This upgrade replaces low-poly primitives with original high-detail Blender 5.2
geometry, Linear Color Space PBR rendering, custom borosilicate glass and
chemical solution shaders, and a lightweight built-in HDR post-processing stack,
while preserving the curated → redox → dynamic resolution order, staged sample
workflow, safety consequences, and `CharacterController`.

## High-Detail Authored Geometry & PBR Textures

The original Blender kit (`SourceAssets/Original/ModernLab/build_lab_kit.py`)
contains **21 modules, 147 meshes, 102,377 source vertices, and 94,441
polygons**:

- **Furniture & Architecture**: epoxy resin workbench with curved chrome drawer
  handles and recessed power rail, high-detail `StarterTray`, `Hood` with DIN
  colour-coded gas/water/vacuum valves and digital airflow controller panel,
  `StorageLeft`/`StorageRight` with chrome anti-roll guard rails and under-shelf
  LED bars, `Sink` with arched gooseneck chrome faucet, DI water spout, soap
  pump and low-profile drying rack, `RoomDetail` with daylight sky windows,
  illuminated EXIT sign and overhead stainless utility conduits, plus recessed
  aluminium `CeilingFixture` LED panels.
- **Laboratory Instruments & Safety Gear**: `Hotplate` with white ceramic deck,
  glowing thermal warning ring, dual LED display and temperature-probe mast;
  `GasWashTrain` with twin borosilicate Dreschel scrubbers, emerald scrubbing
  solution, bent glass arch tubing and pressure gauge; `AnalysisStation` with a
  binocular compound microscope, UV-Vis spectrophotometer display and analytical
  balance; `ReagentRack`; `TestTubeRack` with real circular tube apertures;
  `PpeLocker` showcase cabinet with draped protective suit and dual-cartridge
  respirator; `EmergencyShower` with deluge bell and eyewash bowl.
- **First-Person Presentation & Glassware**: articulated 5-finger nitrile-gloved
  hands and tailored lab coat sleeves (`ChemistArmLeft`, `ChemistArmRight`),
  thin single-wall borosilicate `ReactionFlask` with rolled lip and ceramic mL
  graduation ticks (eliminating the nested double-wall visual artifact), and
  Schott-style `ReagentBottle` shells with anti-drip pouring rings, knurled GL45
  caps, and runtime curved wraparound formula labels.
- **Deterministic PBR Textures**: porcelain floor tiles (albedo, grout normal,
  metallic/smoothness), epoxy worktop, brushed stainless steel, architectural
  wall paint, daylight sky windows, UV-Vis spectrum screen, hood airflow panel,
  hotplate LED screen, and illuminated EXIT sign. Standard materials enable GPU
  instancing.

The interior uses a photographed-style plaster surface and a daylight panorama
projected continuously across the existing window mullions. The analysis bench
has a steel-clip research file and a curled receipt on a tray. Both provide
in-world access to the matching operations page, with live printed text in
Vietnamese and English. Paper and slate artwork is imported from Resources.
Ceiling diffusers emit light, while paint normals retain surface detail under
daylight. Matte blue nitrile has a distinct finish from bench fixtures. The
world-label shader uses scene depth to occlude printed markings.
[Original image provenance](../../SourceAssets/Original/ModernLab/realism-provenance.json)

## Linear HDR Lighting, Shaders & Post-Processing

- **Linear Color Space & HDR Camera**: `ProjectSettings` uses Linear color space
  (`m_ActiveColorSpace: 1`) with an HDR `Chemist Camera` and depth for gas
  intersections. High Quality also requests depth normals for SSAO.
- **Custom Shaders (Built-in RP, zero external packages)**:
  - `LabWindowGlazing.shader` projects the daylight panorama with subtle grazing
    tint and angle-dependent displacement across the authored panels.
  - `LabWorldInk.shader` draws the shared glyph atlas with depth testing.
  - `LabGlass.shader` renders borosilicate Fresnel reflection, rim highlights
    and condensation above the meniscus in one back-face-culled pass.
  - `LabLiquid.shader` estimates the optical path through the tapered liquid
    column, applies RGB Beer–Lambert attenuation, and renders pour streaks,
    suspended particles, bottom turbidity gradients and effervescence foam.
  - `LabPrecipitate.shader` shades wet gels, flocs, powder and faceted crystals,
    plus corroding solid reactants and metallic deposits. A wet gel blends
    through the liquid while chunks and other sediments write opaque depth.
  - `LabParticle.shader` draws bubble rims, surface fizz and sediment grains
    with soft alpha blending. `LabGasPlume.shader` composites up to 20 procedural
    puffs in one draw with soft intersections against opaque scene depth.
  - `LabPostProcess.shader` + `LabPostProcessing.cs`: half-resolution bilateral
    DepthNormals Contact SSAO, 3-mip Kawase HDR Bloom (threshold 1.15, scaled
    down under Reduced Motion), Narkowicz ACES Filmic tone mapping, and subtle
    architectural grading/vignette.
- **High Quality lighting and reflections** use a soft directional daylight key (2 cascades, 22 m),
  pixel workbench and angled fume-hood task spotlights, vertex architectural
  zone fill lights, bounded dynamic vessel reaction glow (attenuated in Reduced
  Motion), and two runtime HDR reflection probes (512 px room, 256 px hood).

## Windows performance

| Preset | MSAA | SSAO | Bloom levels | Room / hood probes | Particle budget |
| --- | --- | --- | --- | --- | --- |
| PerformanceIGpu | Off | Off | 0 | 256 / 128 px | 45% |
| Balanced | 2× | Off | 2 | 256 / 256 px | 75% |
| HighQuality | 4× | On | 3 | 512 / 256 px | 100% |

The effects scale (75%, 85% or 100%) changes SSAO and bloom buffer dimensions.
The camera and HUD stay at native resolution. Adaptive 60 can reduce these
buffers and temporarily disable bloom. On PerformanceIGpu it shortens the
shadow distance from 12 m to 6 m, then disables shadows if overload persists.
Quality recovers in steps when frame times stabilize. Each probe updates at
startup and when its resolution changes.

Run the Windows player with `-profileLab -profilePreset Balanced -profileBackbuffer -profileOutput output/balanced.json`
to measure a windowed, uncapped room view with two reactions. The player
requests 1920×1080 and records the actual dimensions, hardware and API.
Omitting `-profileBackbuffer` forces an offscreen HDR camera render for hidden
players. The test suspends Adaptive 60 and samples 300 frames after 90 warmup
frames. Inspect `renderedFrames`, `reactionsVerified`, `gpuTimingSamples`,
`p95FrameMs`, `p99FrameMs` and `p95GpuMs`. A 60 FPS result requires the
backbuffer path, both reactions, all frames rendered, valid GPU timings for
at least 95% of samples and mean frame, p95 frame and p95 GPU times at or
below 16.67 ms. The result applies only to the measured hardware and scene.

## Integration & Gameplay Preservation

`ModernLabArtIntegration` builds identity-root Unity prefabs with the FBX axis
conversion isolated on a visual child. `ModernLabArt.Install` attaches these
prefabs beneath existing gameplay anchors, aligns the fume hood fan switch
collider onto the authored pillar controller, disables replaced primitive
renderers and legacy floor grid bars, and keeps all interaction colliders,
raycasts, and approved flask/test-tube geometry intact. Source:
[original kit](../../SourceAssets/Original/ModernLab/README.md).

## Reaction optics

`ReactionSimulator` attaches a `ReactionVisualProfile` to its assessment.
`ReactionVisualResolver` reads the products and phase markers in the resolved
equation, the remaining input fractions, and the outcome's concentration,
mass, rate and temperature. The simulator alone determines the equation,
stoichiometry, yield, hazard and collection. The optical profile drives the
display independently for each vessel.

`ChemicalOpticalCatalog` imports the 40 reviewed reagents and 45 reviewed
matrix records. Phase-specific optical overrides cover representative salts,
metals, ions, gas and aerosol colours. `MatrixOpticalRules` uses oxidation
state, chromophore, ligand, solubility, family and phase for the remaining
entries across all 565 coordinates and 541 unique formulas. Concentration and
estimated optical path control absorption. Wet aggregate density, size and
viscosity control settling in the Stokes regime. RGB coefficients, aggregate
sizes and appearances for rule-derived compounds are approximations for this
simulation. [IUPAC Beer–Lambert law](https://goldbook.iupac.org/terms/view/B00626/plain)
[USGS settling model](https://pubs.usgs.gov/sir/2007/5008/pdf/section4.pdf)

- The solution starts with the dissolved input ions and ends with the soluble
  products and excess reagents. Pour streaks disperse over 1.53 seconds.
  Completed `liquid.sharedMaterial.color` equals
  `ReactionOutcome.VisualProfile.Solution.EndColor`.
- Gelatinous, flocculent, powder and crystalline deposits have independent
  colours and settling rates. Fe(OH)₂ particles near the surface can brown
  as described by the reviewed observation. The reviewed aluminium hydroxide
  observation supports a visual redissolution in excess base.
- Bottom fragments shrink according to the limiting quantity, with excess
  material and catalyst fragments retained. Metal displacement coats a solid
  fragment while soluble ions determine the liquid colour. In the iron/copper
  displacement example a copper coating sits below a clear pale-green solution.
- Gas bubbles can nucleate on exposed solid surfaces. The rim at the meniscus
  catches small bursts and foam during vigorous release. H₂, O₂, CO, CO₂, H₂S,
  SO₂, NH₃, HCl and NO have colourless profiles. NO₂ is warm brown, Cl₂ is
  yellow-green, Br₂ is red-brown and heated I₂ has violet vapour. NH₄Cl appears
  as a fine white solid aerosol when formed from ammonia in the reaction.
  The hood fan draws released puffs toward the rear extraction slots.
- Heat drives faint steam, condensation over the liquid and subtle convection.
  Reduced Motion uses a stationary camera and liquid surface, immediate
  solution/settled colours, dimmer thermal cues and slower, sparser bubbles
  and vapour. Pause freezes the vessel clock and scaled particle simulation.

The optical model serves the existing reaction catalogue. An ammine or
amphoteric solute profile can render when a reaction outcome contains that
species. The current aluminium observation is the authored trigger for an
excess-base redissolution effect. Visual fill tops out below the neck to
preserve the headspace.

## Verification & Limits

Reproduce the high-detail export and Play Mode visual review from the project
root:

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --python SourceAssets/Original/ModernLab/build_lab_kit.py
& 'C:/Program Files/Unity/Hub/Editor/6000.5.3f1/Editor/Unity.exe' -batchmode -quit -projectPath C:/Users/admin/MyProject/chemistryLAB -executeMethod ChemistryLab.Desktop.Editor.DesktopLabBuild.CreateScene -logFile Logs/integrate.log
& 'C:/Program Files/Unity/Hub/Editor/6000.5.3f1/Editor/Unity.exe' -batchmode -quit -projectPath C:/Users/admin/MyProject/chemistryLAB -executeMethod ChemistryLab.Desktop.Editor.DesktopLabBuild.ValidateOnly -logFile Logs/validate.log
& 'C:/Program Files/Unity/Hub/Editor/6000.5.3f1/Editor/Unity.exe' -batchmode -projectPath C:/Users/admin/MyProject/chemistryLAB -executeMethod ChemistryLab.Desktop.Editor.LabVisualReview.Capture -reviewOutput output/visual-upgrade/reaction-optics -reviewNoVideo -logFile Logs/visual-review.log
python SourceAssets/Original/ModernLab/check_project.py
```

Play Mode captures go to `output/visual-upgrade/reaction-optics`. The 1920×1080
reaction views include suspended and settled copper hydroxide, lead iodide
crystals, copper-coated iron, carbonate bubbles, hood extraction of NO₂,
permanganate fading, hot-glass condensation, Pause and Reduced Motion. The
same run writes `overdraw.json` with a 4-layer limit. Unity 6000.5.3f1 on
Direct3D 11 passed 40 Play Mode assertions, measured 0 managed allocation bytes
in the sampled vessel ticks and recorded a maximum of 3 layers across 8 views.

The current data check records the optical coverage for the catalogue, matrix,
curated outcomes in both reactant orders, all redox rules, and the resolved
dynamic catalogue pairs. [Validation report](../../BuildReports/desktop-validation-report.json)

Remaining limits: the room still spawns at runtime (no baked lightmaps), glass
uses Fresnel/reflection rather than screen-space refraction, and full windowed
GPU/backbuffer frame-rate certification remains outstanding.
