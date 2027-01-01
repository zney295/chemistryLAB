---
name: chemistry-lab-presentation
description: Design or review Chemistry Lab 3D UE 5.9 Slate Vector HUD, Menu/Lobby/Shop/Achievements/Journal UI, 12-language localization, modal focus, and Key Rebinding.
---

# Anti-AI-Slop UI & Game Shell (`UnrealProject/Source/ChemistryLabUE5/`)

Start with `ue5_nextgen/ROADMAP_AND_SPEC.md` (Section 4). All active UI is built in **UE 5.9 Slate (`SLabHudOverlay`, `SLabMenuOverlay`)** and `ULabLocalizationSubsystem`. Never use legacy `AHUD::DrawHUD()` bitmap fonts (`GEngine->GetMediumFont()`).

## Typography & Anti-AI-Slop HUD

- Use FreeType vector `FCoreStyle::GetDefaultFontStyle("Bold"/"Regular", Size)` (UE 5.9 bundled `Roboto` + `DroidSansFallback`) so Vietnamese diacritics, CJK, Cyrillic, and chemical glyphs (`H₂O`, `Cu²⁺`, `⇌`, `→`) render razor-sharp at 1080p/1440p/4K with zero `?` or tofu `□□□`.
- Keep the lab bench visible: compact top-left vessel telemetry card (only when looking at a vessel) with a color-coded **pH spectrum bar (0–14)**, compact top-right hood/menu chip, clean **1-line** bottom tool/prompt strips (no cramped multi-line wrapping), floating formatted equation pill, and `V` for optional composition inspector.
- Collapse the entire gameplay HUD (`EVisibility::Collapsed`) whenever a modal menu/console/shop is open.
- Never translate chemical formulas or equation symbols. Keep all UI strings in `UnrealProject/Content/Data/localization.json` across all 12 locales (`en`, `vi`, `zh-Hans`, `ja`, `ko`, `de`, `fr`, `es`, `pt-BR`, `ru`, `pl`, `tr`) with identical key counts and strict UTF-8 encoding (zero stray `?` separators).

## Menus, Modal Focus & Game Shell Contracts

- **Input & Focus Safety:** When an `SEditableTextBox` (e.g., Forensic guess input) has keyboard focus, never hijack `Tab` or letter keys in `OnPreviewKeyDown`; allow `Escape` to cancel/back cleanly and restore game-only input + hidden cursor on resume.
- **Key Rebinding:** Persist custom bindings in `Saved/LabUserProfile.json` and rebuild `UInputMappingContext` live so AZERTY/QWERTZ keyboards work seamlessly.
- **Core Game Shell (M1–M2 Targets):**
  - **Loading Screen:** Async map load + PSO pre-warm + progress bar + localized chemistry tip (`< 2s` blank black screen).
  - **Main Menu / Lobby:** Continue (when profile exists), Chaos Sandbox, Career (Forensic/Synthesis), Journal & Achievements, Settings, Quit — clean `Esc` back stack.
  - **Shop / Supply Catalog & Economy:** `Lab Credits` earned from purity/safety contracts, spent on consumables & instrument upgrades, anti-softlock basic grant contract.
  - **Achievements & Lab Journal:** Persistent JSON milestones + non-intrusive 3s toast (instant under `ReducedMotion`) + discovered equation archive.
- Verify layout without overlap at `16:9`, `16:10`, and `21:9` using real GPU screenshots (`05_HUD_And_Menu.png`, `06_Menu_Open.png`).
