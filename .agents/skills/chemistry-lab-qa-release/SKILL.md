---
name: chemistry-lab-qa-release
description: Validate Chemistry Lab 3D ChemSimCore tests, Blender art audit, UE 5.9 C++ build, headless smoke tests, mandatory GPU D3D12 screenshot review, and Win64 Shipping packaging.
---

# QA, Visual Review & Win64 Release (`ue5_nextgen/`)

Follow the 6 sequential quality gates in `ue5_nextgen/ROADMAP_AND_SPEC.md` (Section 5). Never run two UE 5.9 processes (`Build.bat`, `UnrealEditor-Cmd.exe`, `RunUAT.bat`) concurrently, and always ensure `UnrealEditor.exe` is closed before compiling or packaging.

## Prerequisite Guardrails

- Confirm `%APPDATA%\Unreal Engine\UnrealBuildTool\BuildConfiguration.xml` keeps `<bAllowUBALocalExecutor>false</bAllowUBALocalExecutor>` and `<MaxParallelActions>4</MaxParallelActions>` (prevents `UbaDetours.dll` ICE crashes and respects 24 GB RAM).
- Confirm `C:` has `> 25 GB` free before running `RunUAT.bat BuildCookRun`.
- For documentation-only changes, run static checks only (UTF-8, Markdown links, JSON syntax, `git diff --check`) — do not launch UE 5.9.

## Gate 1–4 — Core, Art, Editor Compile & Headless Smoke

```powershell
# Gate 1: ChemSimCore (must run with cwd = ue5_nextgen/ChemSimCore)
Push-Location ue5_nextgen\ChemSimCore
.\build\msvc_win64\chemsim_tests.exe
.\build\msvc_win64\chemsim_abi.exe
Pop-Location

# Gate 2 & 3: Art audit + UE 5.9 scaffold + Editor compile
python ue5_nextgen\ArtPipeline\verify_ue5_assets.py
$env:PYTHONIOENCODING="utf-8"; python ue5_nextgen\UnrealProject\validate_ue5_scaffold.py
& "C:\Users\admin\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" ChemistryLabUE5Editor Win64 Development -Project="$PWD\ue5_nextgen\UnrealProject\ChemistryLabUE5.uproject" -WaitMutex -FromMsBuild

# Gate 4: Import/map rebuild + NullRHI smoke test
powershell -ExecutionPolicy Bypass -File ue5_nextgen\UnrealProject\Scripts\Run_UE5_ImportAndBuildMap.ps1
```

Require: `chemsim_tests` 100% PASS, `verify_ue5_assets.py` `PASS []`, `validate_ue5_scaffold.py` PASS, `Build.bat` 0 errors, `UE5_PLAYABLE_LAB_PASS` (0 import warnings), and `ue5_nextgen/Reports/ue5_smoke_report.json` `status: "passed"`.

## Gate 5 — Mandatory Real GPU Visual Review

Never claim visual/UI/animation/lighting work is complete from NullRHI or static tests alone:
- Run `ue5_nextgen/UnrealProject/Scripts/ue5_capture_visual_review.py` on real GPU D3D12 (and verify DX11 Potato when lighting/scalability changes).
- Inspect **every** generated `1920×1080` PNG in `ue5_nextgen/Reports/VisualReview/` (`01_Lab_Overview.png` through `06_Menu_Open.png`) directly by eye for exposure, ceiling/worktop/floor contrast, arm/glove lighting & grip alignment, label legibility, liquid/precipitate/plume/flame quality, and HUD/Menu glyph cleanliness (zero `?` or `□□□`).

## Gate 6 — Win64 Shipping Standalone Package

```powershell
& "C:\Users\admin\Epic Games\UE_5.9\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun `
  -project="$PWD\ue5_nextgen\UnrealProject\ChemistryLabUE5.uproject" `
  -noP4 -platform=Win64 -clientconfig=Shipping `
  -cook -allmaps -build -stage -pak -archive `
  -archivedirectory="$PWD\ue5_nextgen\Builds\Windows-x64"
python ue5_nextgen\UnrealProject\Scripts\repair_win64_bootstrap.py "ue5_nextgen\Builds\Windows-x64\Windows"
```

- Verify `BUILD SUCCESSFUL` (exit 0), both EXEs, `.pak`/`.ucas`/`.utoc`, byte-identical staged JSONs (`ChemSimData/reagents.json`, `ChemSimData/contracts.json`, `Content/Data/localization.json`), `Play_Ultra_DX12.cmd`, and `Play_Potato_DX11.cmd`.
- Run brief timed smoke launches (`-dx11` and `-dx12`), verify responsive windows and clean exit, update `ue5_nextgen/Reports/SHA256.txt` and UTF-8 `ue5_nextgen/Reports/global_release_checklist.md`.
- Note honestly that Shipping builds disable runtime logs (window launch checks do not certify internal assertions or subjective playfeel). Confirm `git status --short` has no unintended changes outside `ue5_nextgen/` (and updated root docs/skills when requested).
