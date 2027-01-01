---
name: chemistry-lab-engine
description: Extend or review Chemistry Lab 3D ChemSimCore (C++20/C99 ABI), reagent/contract JSON catalogs, reaction kinetics, pH/calorimetry/optics solvers, and UE 5.9 LabSimSubsystem bindings.
---

# Chemistry Engine (`ue5_nextgen/ChemSimCore/` & `LabSimSubsystem`)

Start with `ue5_nextgen/ROADMAP_AND_SPEC.md`. All active chemistry logic lives in engine-agnostic C++20 under `ue5_nextgen/ChemSimCore/` so PC (UE 5.9) and future Mobile share one simulation core. Do NOT edit legacy Unity `Assets/ChemistryLab/` unless explicitly asked.

## Protect the C99 ABI & Data Truth

- Treat `ChemSimCore/include/chemsim/chemsim_c_api.h` as **additive-only**: never break or reorder the existing 15 C functions or the 22-field `ChemVesselVisualSnapshot` struct (160 B).
- Keep all stoichiometry, continuous multi-step kinetics, charge-balance pH, calorimetry + Newton cooling, linear Beer–Lambert absorbance, pH indicators (0–4), flame-test RGB (7 ions), and career contract scoring inside `ChemSimCore/src/core.cpp` and `src/state.hpp`. Never hardcode reaction outcomes in Unreal actors or UI.
- Preserve commercial aqueous fractions (`HCl 37%`, `NH3 25%`, `HNO3 68%`, `H2O2 30%`, `H2SO4 98%`) and `0.0 L` liquid in dry vessels. Never lock out continuous multi-step reactions or drop-wise titration (`0.05 mL`).
- Keep reagent and contract records data-driven in `ChemSimCore/data/reagents.json` and `data/contracts.json`, and sync BOTH files to `ue5_nextgen/UnrealProject/ChemSimData/` whenever modified.
- Preserve `LabTypography.h` and `LabEquationFormatter` strictly in UTF-8: format universal chemical notation (`H₂O`, `Cu²⁺`, `Pb(NO₃)₂`, `⇌`, `→`) for display only without translating chemical symbols or giving real-world lab safety instructions.

## Build & Verify (MSVC Release `/MD` Only)

1. Expand `ChemSimCore/tests/tests.cpp` and `tests/abi.c` for every new reagent, reaction, indicator, flame color, or contract rule.
2. Build **Release `/MD`** (NEVER Debug `/MDd`, which breaks UE 5.9 linking) with VS 2026 `vcvars64.bat -vcvars_ver=14.38` + CMake + Ninja into `ChemSimCore/build/msvc_win64/`.
3. Copy `ChemSimCore.lib` to `ue5_nextgen/ChemSimCore/lib/Win64/ChemSimCore.lib` and confirm zero `MSVCRTD` directives.
4. Run `chemsim_tests.exe` and `chemsim_abi.exe` with working directory `ue5_nextgen/ChemSimCore` (required so `"data"` resolves cleanly) and require 100% PASS.
5. Keep `UnrealProject/Source/ChemistryLabUE5/Private/LabSimSubsystem.cpp` and `validate_ue5_scaffold.py` synchronized with every C ABI function and snapshot field.
