---
name: chemistry-lab-motion-vfx
description: Tune Chemistry Lab 3D Blender 5.2 ArtPipeline assets, 43-bone FPS arms, animations, socket grip, Quaternion pours, Beer–Lambert optics, conical precipitate, labels, lighting, and VFX in UE 5.9.
---

# Motion, Glassware, Optics & VFX (`ArtPipeline/` & UE 5.9)

Start with `ue5_nextgen/ROADMAP_AND_SPEC.md` (Sections 3.1–3.5). Work inside `ue5_nextgen/ArtPipeline/` (Blender `5.2`) and `ue5_nextgen/UnrealProject/`. Do NOT modify legacy Unity files.

## Rigging, Hands & Movement

- Preserve the 43-bone `SK_ChemistArms_UE5` rig (`36,196` verts, `72,384` tris, 0 degenerate tris, 0 UV overlap, weight error `< 1e-5`).
- Keep hand animations **asymmetrical and realistic**: right hand holds a firm steady grip (`< 5°` 3D drift across frames 1–49 in `Anim_Grip_ReagentBottle`, never looping open-clench), left hand stays poised for support/uncapping. Export each clip as an individual single-take FBX under `ArtPipeline/Exports/Anims/`.
- Attach held tools to `Arms` socket `tool_grip_r` (with calibrated `ArmsOffset`/`ArmsRotation`). Always use **Quaternion (`FQuat::Slerp`)** for pouring tilt — never Euler Pitch past `±90°` (gimbal flip).
- Respect `bReducedMotion`: disable walk-bob/look-sway and limit pour tilt (`≤ 15°`) instantaneously.

## Glassware, Labels & Physical Realism

- Match containers scientifically: clear GL45 bottles for aqueous liquids, amber ground-stopper bottles for light-sensitive reagents (`AgNO3`, `HNO3`, `H2O2`), wide-mouth powder jars (`PowderJar`) for solid salts, alkali oil-immersion jars (`AlkaliJar`) for `Na`/`K`.
- Lay elongated bench tools (`GraduatedPipette`, `MetalTongs`) naturally flat on the 95 cm worktop (`~95.6–96.4 cm`) — never upright like floating sticks.
- Export `SM_Flask250_PrecipitateLayer` strictly inside the Erlenmeyer inner cone so precipitate never clips glass walls. Never use raw Engine Cube/Cylinder primitives for visible lab stations or precipitate.
- Verify `PaperLabel_UV` orientation (unmirrored, right-side-up) and generate crisp `512×512` PNG labels with Unicode formulas and red-diamond GHS pictograms in `ArtPipeline/Exports/Labels/`.

## Optics, Lighting & VFX (DX12 Ultra + DX11 Potato)

- Wire all PBR maps (`Albedo`, `Normal`, `Roughness`, `Metallic`) and emissive screens (`AnalysisScreen`, `ExitSign`, `HoodPanel`, `HotplateScreen`, `SkyWindow`) with proper UV tiling (`Floor 8×8`, `Wall 6×2`, `Worktop 3×2`) and map all 27 `ModernLabKit` slots.
- Drive liquid height via shader `FillFraction` with a crisp concave meniscus line (do NOT squash liquid mesh `Scale.Z`, which breaks conical wall hug). Normalize `PrecipitateMorphology / 4.0` so all 4 precipitate types differ visually. Push `FastPath` to both `GlassMat` and `Liquid`.
- Never leave Niagara templates auto-activated on empty vessels (`Plume->SetAutoActivate(false)`). Drive `PlumeMesh`/`FlameMesh`/Niagara strictly from `GasPlumeRGB`/`GasPlumeOpacity` and `GetFlameColor`.
- Always verify lighting, arms shading, labels, and VFX with real GPU D3D12 screenshots (`ue5_capture_visual_review.py` -> inspect PNGs directly by eye), never by static checks alone.
