# Chemistry Lab 3D Agent Guide

This file is the persistent operating context for coding agents. Repository
instructions override generic skill advice.

## Project Identity

> **Active Direction (2026-12-27): UE 5.9 (`ue5_nextgen/`) is the active PC development track.**
> Do NOT resume developing or replacing the legacy Unity project (`Assets/ChemistryLab/`) unless the user explicitly asks to work on Unity. Keep legacy Unity files preserved intact (`ue5_nextgen/UnrealProject/Scripts/ue5_build_playable_lab.py` still reads `Assets/ChemistryLab/Art/ModernLab/ModernLabKit.fbx` and environment textures).

- **Active Engine & Core:**
  - Simulation core: `ue5_nextgen/ChemSimCore/` — pure C++20 + C99 ABI (`chemsim_c_api.h`), engine-agnostic so PC and future Mobile share one chemistry truth source.
  - Art & Audio pipeline: `ue5_nextgen/ArtPipeline/` — Blender `5.2` scripts, FBX assets, `512×512` GHS labels, 44.1 kHz WAV SFX.
  - PC Runtime: `ue5_nextgen/UnrealProject/` — Unreal Engine `5.9` (`C:\Users\admin\Epic Games\UE_5.9`), C++20, Slate Vector UI, Enhanced Input, Niagara, 4 graphics tiers (`Ultra DX12 Lumen` down to `Potato DX11`).
  - Packaged Build & Reports: `ue5_nextgen/Builds/Windows-x64/Windows/` and `ue5_nextgen/Reports/`.
- **Legacy Reference (Read-Only unless requested):** Repository root `Assets/ChemistryLab/` (Unity `6000.5.3f1`, C#) and `docs/`.
- **Product Disclaimer:** Educational chemistry simulation, not real laboratory operating or safety guidance.

## Read First

1. Read `ue5_nextgen/ROADMAP_AND_SPEC.md` for near-term/long-term roadmap, full technical requirements (animations, realism, lighting, physics, lab instruments, game shell: loading, lobby, shop, currency, achievements, journal) and measurable verification gates.
2. Read `ue5_nextgen/README.md` and root `README.md` for current status, controls, and build commands.
3. Read the relevant repository `SKILL.md` under `.agents/skills/` before editing code, assets, UI, or build pipelines.

## Non-Negotiable Product Contracts

- **Single Simulation Truth (`ChemSimCore`):** Keep all chemistry kinetics, equilibrium pH, calorimetry, Beer–Lambert optics, indicators, flame colors, and career contract evaluation inside `ue5_nextgen/ChemSimCore/` behind the additive-only C99 ABI (`chemsim_c_api.h`). Never hardcode reaction outcomes in Unreal UI/Actors.
- **Physical Interaction:** No reactions in the player's hand. Reagent containers must be uncapped before dosing; solid jars (`PowderJar`/`AlkaliJar`) and liquid bottles use scientifically matched vessels/caps/labels.
- **Safety & Consequences:** Unsafe reactions are allowed, but must trigger clear hazard flags (`Toxic`, `Flammable`, `Oxidizer`, `Hot`, `Corrosive`), audio alarms, and understandable ventilation/safety/career consequences.
- **Universal Chemical Notation:** Keep formulae and equations universal (`H₂O`, `Cu²⁺`, `Pb(NO₃)₂`, `⇌`, `→`). Translate UI, prompts, observations, and contracts across all 12 supported locales (`en`, `vi`, `zh-Hans`, `ja`, `ko`, `de`, `fr`, `es`, `pt-BR`, `ru`, `pl`, `tr`), never chemical symbols.
- **Accessibility & Performance:** `Reduced Motion` must remain a first-class option (disabling camera bob/sway, limiting pour tilt, instant transitions). `Potato DX11` mode (`r.DynamicGlobalIlluminationMethod=0`, configurable `r.ScreenPercentage`) must remain playable and visually clear on low-spec iGPUs.
- **Visual Verification Before Claiming Done:** Never declare visual, UI, lighting, animation, or glassware changes complete from static checks alone — capture real GPU screenshots (`ue5_nextgen/Reports/VisualReview/`) and inspect them directly.

## Active Runtime Map (`ue5_nextgen/`)

- `ChemSimCore/include/chemsim/chemsim_c_api.h`: C99 ABI contract (15 functions, 22-field `ChemVesselVisualSnapshot`, additive-only).
- `ChemSimCore/src/core.cpp`, `src/state.hpp`: continuous kinetics, charge-balance pH, calorimetry, Beer–Lambert optics, flame tests, contract engine.
- `ChemSimCore/data/reagents.json`, `data/contracts.json`: authoritative reagent & career contract catalogs (synced to `UnrealProject/ChemSimData/`).
- `ArtPipeline/`: `build_ue5_chemist_arms.py`, `build_ue5_lab_glassware_tools.py`, `export_ue5_anims_and_caps.py`, `generate_bottle_labels.py`, `generate_lab_audio.py`, `verify_ue5_assets.py`.
- `UnrealProject/Source/ChemistryLabUE5/`:
  - `LabSimSubsystem`: native `ChemSimCore` bridge, `LabUserProfile.json` persistence, career contracts.
  - `LabScalabilitySubsystem`: 4 graphics tiers (`Ultra DX12` → `Potato DX11`) & live `r.ScreenPercentage`.
  - `LabLocalizationSubsystem`: 12-language loader (`Content/Data/localization.json`).
  - `LabChemistCharacter`, `LabHandIKSolverComponent`: FPS movement, 43-bone arms, socket `tool_grip_r`, Quaternion pour tilt, live Key Rebinding.
  - `LabVesselActor`, `LabLiquidOpticalComponent`: Beer–Lambert `FillFraction` liquid, conical precipitate, `PlumeMesh`/Niagara, audio loops.
  - `LabDirectToolActor`, `LabStationActor`: bottles, jars, burette, pipette, tongs, Bunsen burner + `FlameMesh`, digital pH probe, sink/hood/desk/shower stations.
  - `LabHudOverlay`, `LabMenuOverlay`, `LabHUD`, `LabTypography.h`, `LabEquationFormatter`: FreeType vector Slate HUD & Menu.
- `UnrealProject/Scripts/`: `ue5_build_playable_lab.py`, `Run_UE5_ImportAndBuildMap.ps1`, `ue5_capture_visual_review.py`, `ue5_smoke_test.py`, `repair_win64_bootstrap.py`.

## Anti-AI-Slop UI and Presentation

Keep the lab visible. Use Slate FreeType vector fonts (`Roboto + DroidSansFallback` — never legacy `AHUD::DrawHUD` bitmap fonts). Keep compact top-left vessel telemetry (with pH spectrum bar), clean 1-line bottom contextual strip, floating formatted chemical equations (`H₂O`, `Cu²⁺`, `⇌`, `→`), and `V` for optional species breakdown. Hide the HUD cleanly behind modal menus/consoles. Verify UTF-8 Vietnamese/12-locale glyphs (zero `?` or tofu `□□□`) across 16:9, 16:10, and 21:9.

## Engineering Rules

- Inspect `git status` before editing. Preserve unrelated user changes and never modify legacy Unity files outside `ue5_nextgen/` unless explicitly asked.
- Keep `ChemSimCore` built in **Release `/MD`** (MSVC `14.38`, never `/MDd`) so UE 5.9 Development and Shipping link cleanly.
- Keep `<bAllowUBALocalExecutor>false</bAllowUBALocalExecutor>` and `<MaxParallelActions>4</MaxParallelActions>` in `%APPDATA%\Unreal Engine\UnrealBuildTool\BuildConfiguration.xml` (prevents `UbaDetours.dll` ICE crash and keeps 24 GB RAM safe).
- Never run concurrent `Build.bat`, `UnrealEditor-Cmd.exe`, or `RunUAT.bat` processes; close `UnrealEditor.exe` before compiling or packaging.
- Monitor `C:` free disk space before cooking/packaging Shipping builds (require `> 25 GB` free).
- Do not commit `Intermediate`, `DerivedDataCache`, `Saved/Logs`, `Saved/Crashes`, local Shipping binaries, or scratch dumps. Keep structured reports under `ue5_nextgen/Reports/`.

## Repository Skill Routing

Read the relevant `SKILL.md` under `.agents/skills/` before editing:

- `.agents/skills/chemistry-lab-engine/SKILL.md`: `ChemSimCore` C++20/C99 ABI, `reagents.json`/`contracts.json`, MSVC Release build, `LabSimSubsystem`, and `LabTypography`.
- `.agents/skills/chemistry-lab-motion-vfx/SKILL.md`: Blender 5.2 `ArtPipeline`, 43-bone arms, animations, socket grip, Quaternion pours, Beer–Lambert optics, conical precipitate, labels, lighting, and VFX.
- `.agents/skills/chemistry-lab-presentation/SKILL.md`: Anti-AI-Slop Slate Vector HUD/Menu, Loading/Lobby/Shop/Achievements/Journal UX, 12-language localization, focus safety, and Key Rebinding.
- `.agents/skills/chemistry-lab-qa-release/SKILL.md`: `ChemSimCore` tests, `verify_ue5_assets.py`, `validate_ue5_scaffold.py`, UE 5.9 `Build.bat`, map import, GPU screenshot review, and Win64 Shipping `RunUAT.bat` packaging.

## Installed Skill Routing

Use the minimum applicable global skill and read its `SKILL.md` before applying it:

- `game-developer`: UE 5.9 C++ architecture, physics, profiling, and core gameplay systems.
- `game-feel`: interaction feedback, hand/camera response, easing, and polish.
- `game-ui-ux`: Slate/CommonUI flow, DPI scaling, accessibility, and input navigation.
- `level-design`: laboratory layout, scale, sightlines, stations, and pacing.
- `audio-design`: bus mixing, SFX variation, ducking, and adaptive ambience.

## Validation

- Run static/core checks first: `chemsim_tests.exe` & `chemsim_abi.exe` (cwd `ue5_nextgen/ChemSimCore`), `verify_ue5_assets.py`, `validate_ue5_scaffold.py` (`PYTHONIOENCODING=utf-8`), and `git diff --check`.
- For UE 5.9 runtime/visual changes: compile `ChemistryLabUE5Editor Win64 Development`, run `Run_UE5_ImportAndBuildMap.ps1` (`UE5_PLAYABLE_LAB_PASS`), `ue5_smoke_test.py`, and inspect real GPU screenshots from `ue5_capture_visual_review.py`.
- For Win64 Shipping release builds: run `RunUAT.bat BuildCookRun`, run `repair_win64_bootstrap.py`, verify staged JSONs and SHA-256 manifest, and run timed DX11/DX12 smoke launches.
- Do not open Unreal Editor or Unity merely to validate documentation-only changes.
- Report honestly which checks ran, which did not run, and any visual/runtime limitations.
