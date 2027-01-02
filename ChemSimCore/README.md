# ChemSimCore v3

ChemSimCore is the C++20 simulation used by the UE 5.9 lab. Its [C99 header](include/chemsim/chemsim_c_api.h) exports 57 functions. The original 50 signatures and their individual return conventions are unchanged. `ChemVesselVisualSnapshot` still has 22 fields and occupies 160 bytes on Win64.

This is an educational simulation. Its parameters and observations are unsuitable for planning real experiments or making safety decisions.

## Architecture and data

A simulation owns a shared, immutable `ChemCatalog`. Each vessel has a dense species ledger, a small list of active IDs, headspace, thermal state, and an equilibrium cache. Cloning shares the vessel store until the first write. A graph generated in a reaction reuses a catalog ID if its canonical SMILES is known. Other products stay with the sample as immutable graphs keyed by canonical SMILES. Composition JSON uses `smiles:<canonical>` for these products. Transfers and separations retain their identity.

| File in `data/` | Purpose |
|---|---|
| `reagents.json` and `contracts.json` | Physical supplies and the 30 existing career contracts |
| `species.json` | Formula, charge, phase, aliases, thermochemistry, protonation, gas data and additional prepared feeds |
| `equilibria.json` | Coordination steps, conditional constants, solubility products and polymorph groups |
| `redox_half_reactions.json` | 44 reduction half-reactions, transfer rates, passivation and selectivity rules |
| `reactions_unified.json` | Balanced special reactions, graph templates, conditions and Arrhenius parameters |
| `organic.json` | SMILES, solvent class, density, normal boiling point, latent heat and Antoine data |

CMake generates `catalog_defaults.hpp` from the five v3 tables and watches them for changes. `chemsim_create_from_memory(reagents, contracts)` parses the two NUL-terminated strings and these embedded defaults with zero filesystem access. `chemsim_create(directory)` also merges optional on-disk rows by ID. Canonical catalog graphs must be unique. Malformed formulas, invalid stoichiometry and unknown references fail catalog creation. Keep all seven files byte-identical in `UnrealProject/ChemSimData/` and `UnrealProject/Content/Data/` when changing the defaults.

### What a tick does

1. The thermal and gas solvers update the active sample. Henry transfer for CO₂, SO₂, H₂S and NH₃ uses temperature-adjusted solubility and a two-film rate with an analytical equilibrium bound. The units for `henry_cp` are mol m⁻³ Pa⁻¹, following [Sander (2023)](https://doi.org/10.5194/acp-23-10901-2023). Cumulative yields, dissolved material, headspace and trap amounts have distinct roles.
2. Fast contact reactions and slower paths use the available inventory. `ConditionRule` checks temperature, pressure, pH, solvent classes, dryness, inert gas, UV, apparatus, catalysts and required equivalents. Activation energies and optional catalyst shifts are in J/mol. Competing paths use a semi-implicit step and share limiting reagents. Zero elapsed time allows contact reactions, including moisture quenching.
3. The active Morel tableau solves charge and component balances in log concentration space. It couples polyprotic dissociation, aquo hydrolysis, stepwise coordination and simultaneous precipitation or redissolution. Warm starts reuse the last solution. The solver bounds exponents and Newton steps, uses LDLᵀ and Armijo backtracking for the liquid problem, and applies smoothed Fischer–Burmeister complementarity with an active-set fallback for solids. A bracketed Brent solver provides the pH fallback. The default is ideal activity, γ = 1. The internal C++ activity option enables damped extended Debye–Hückel corrections. The optional `speciation_molar` JSON object subdivides existing totals and must never be added to the ledger.
4. The redox solver forms compatible pairs, balances electrons by least common multiple, computes Nernst potentials from activities, and applies overpotentials, passivation, kinetic limits and diffusion caps. Reaction heat uses formation enthalpies. A final equilibrium solve reconciles products before readout. See [Bratsch’s standard potentials](https://srd.nist.gov/jpcrdreprint/1.555839.pdf) and [Harvey’s formation constants](https://chem.libretexts.org/Bookshelves/Analytical_Chemistry/Analytical_Chemistry_2.1_by_David_Harvey/07%3A_Appendix/7.12%3A_Formation_Constants).

### Declaring contact and assay reactions

Each of the 36 special pathways in `reactions_unified.json` uses signed integer `terms` and a `stage`. Within a stage the engine processes `sequence` values in ascending order. Paths at the same sequence compete against one snapshot. `immediate` permits a reaction at zero elapsed time. Heat is in J per mole of reaction extent. The loader checks elements and charge including signed proton markers such as `boundAc`.

An optional `bounds` array limits the extent to the smallest of the available reagent amounts and each expression `(molar * volume_l + sum(weight_i * moles_i)) / divisor`. The default molarity and divisor are 0 and 1. This accounts for finite surface capacity, proton equivalents or available ligands. Each rule with such bounds needs a distinct sequence within its stage. `min_molar` requires each listed concentration, while `any_present` gates exchange with a reservoir when one of the indicated species is present. A rule with no equation performs internal bookkeeping without a journal entry.

### Organic model

`src/organic/mol_graph.cpp` implements a bounded [OpenSMILES](https://opensmiles.org/opensmiles.html) graph with up to 64 atom records and 128 bonds. Explicit hydrogen atoms count toward that limit. The graph uses CANGEN-style canonical labeling, a Horton cycle basis over GF(2), Hückel aromaticity, 32 functional group bits and site records. Tetrahedral and alkene assignments use the first three [CIP sequence rules](https://iupac.qmul.ac.uk/BlueBook/). Cyclohexane chair populations use Boltzmann weights and substituent A-values.

`src/organic/organic_rewriter.cpp` generates competing SN1, SN2, E1 and E2 products, HBr additions, PCC and permanganate oxidations, Grignard and hydride quenching, Boc and TBS protection or cleavage, DCC amide coupling with solid DCU, Fischer esterification and saponification. A proposed graph rewrite must balance all elements and charge before its extent is applied. The `feed` fields add simulation inputs such as `DMSO`, `2-bromobutane`, `NaOEt`, `EtMgBr`, `PCC`, `Boc2O`, `TBAF` and `DCC` without changing the 102-item cabinet or the Demo selection.

## Seven additional C99 calls

Each new function returns **0 on success and 1 on error**. Initialize each nonnegative ID by calling `chemsim_vessel_reset`. The caller owns every output buffer. JSON capacities include the terminating NUL. A failed text call clears the first byte of a writable buffer. IR and TLC reject blind samples. Fractions retain blind provenance.

| Function | Input and result |
|---|---|
| `chemsim_vessel_set_conditions` | Sets apparatus, atmosphere, pressure in (0, 100] atm, and a 0/1 UV flag. Reset restores open air at 1 atm with UV off. |
| `chemsim_vessel_get_conditions` | Writes all four values through required output pointers. Use `ChemApparatusMode` and `ChemAtmosphere` from the header. |
| `chemsim_vessel_get_ir_spectrum` | Writes 2–65,536 floats of percent transmission from 4000 down to 400 cm⁻¹ inclusive. Optional peak JSON contains `cm_1`, `fwhm_cm_1`, `absorbance` and `assignment`. Pass `NULL, 0` to omit the peak list. |
| `chemsim_vessel_run_tlc` | Takes an ethyl acetate volume fraction in [0, 1] and `ChemTLCModifier`. Returns an array sorted by increasing `rf` with `id`, `canonical_smiles`, `mole_fraction`, `uv_active`, `i2_stain`, `kmno4_stain` and `tailing`. |
| `chemsim_vessel_extract_lle` | Moves two liquid layers from the funnel to distinct organic and aqueous receivers. Writes 1 when the organic layer is denser and 0 otherwise. |
| `chemsim_vessel_distill_step` | Applies watts for the specified seconds. Outputs head temperature in °C and mL collected this step. Reflux returns condensate to the pot. Simple and fractional modes use one and seven effective plates respectively. |
| `chemsim_organic_perceive_smiles_json_utf8` | Takes a NUL-terminated SMILES string without a simulation handle. Returns `canonical_smiles`, `formula`, `charge`, `molar_mass`, `groups`, `sites`, `rings`, `stereo`, `logP`, `bp_c` and `ir_peaks`. Site and stereo indices refer to the zero-based input atom order. |

Both separation calls take distinct vessel IDs in the same simulation. They validate the staged samples before committing any changes. For a static-link host that maintains one clone per physical vessel, [`chemsim::VesselBatch`](include/chemsim/vessel_batch.hpp) stages slot zero from two or three clones of the same catalog. Call the C function on the batch and commit only on success. Other slots, including gas traps, stay with their owners. See `ULabSimSubsystem` for this pattern.

### Interpretation and limits

Spectra combine mole-weighted pseudo-Voigt absorbances before conversion to percent transmission. Carbonyl bands use a −25 cm⁻¹ conjugation shift and +65 or +30 cm⁻¹ four- or five-membered ring shifts. See the [IR correlation table](https://chem.libretexts.org/Ancillary_Materials/Reference/Reference_Tables/Spectroscopic_Reference_Tables/Infrared_Spectroscopy_Absorption_Table). The silica TLC model uses Snyder eluent strength with simulated adsorption and stain response. [Wildman–Crippen](https://doi.org/10.1021/ci990307l) atom fragments and Henderson–Hasselbalch ionization estimate the [liquid extraction](https://chem.libretexts.org/Bookshelves/Organic_Chemistry/Organic_Chemistry_Lab_Techniques_(Nichols)/04%3A_Extraction/4.05%3A_Extraction_Theory) ratio. Density determines layer order.

Vapor pressure uses catalog Antoine coefficients in mmHg and °C within their stated ranges and Clausius–Clapeyron elsewhere. Boiling points prefer catalog measurements, with [Joback and Stein–Brown](https://www.eq.uc.pt/~nuno/eps/Edicoes_anteriores/2013-14/aula10/Prop%20Termo.pdf#page=17) estimates for new graphs. Rayleigh cuts and Fenske enrichment enforce the [ethanol–water azeotrope](https://www.extension.purdue.edu/extmedia/ae/ae-117.html) at 95.6% ethanol by mass. This clamp is a binary approximation. The [NIST Chemistry WebBook](https://webbook.nist.gov/cgi/cbook.cgi?ID=C64175&Mask=4#Thermo-Phase) provides reference phase data.

The kinetic coefficients, gas transfer, colored precipitates, synthetic spectra, and conditional formation constants are teaching approximations. Concentrated copper gel and ammonia use a separate conditional endpoint for the legacy Schweizer contract. Account for the analytical proton markers and cumulative gas counters when interpreting composition. General nonideal mixtures, CIP rules 4–5, axial stereochemistry and arbitrary rearrangements are outside this model.

## Physical supplies

The cabinet uses the catalog phase as its dosing unit. The Full catalog contains 83 solids (81 powders or crystals and two alkali metals) and 19 liquids. Use `chemsim_vessel_add_reagent` in grams for solids. Volume-based supply calls reject a solid ID suffixed with `-supply`. Explicit reference solutions remain available to legacy simulation clients. Contracts specify solid masses with `setup_g` and liquid volumes with `setup_ml`. Dispatches prepare their samples with the same units. The solvent can enter before or after a solid. A measured transfer between vessels debits the source and records each accepted aliquot on the receiver's titration curve.

The educational model uses approximate room-temperature aqueous solubility limits for [iodine](https://inchem.org/documents/icsc/icsc/eics0167.htm) and [phenol](https://inchem.org/documents/icsc/icsc/eics0070.htm). See also the [WHO phenol physical properties](https://inchem.org/documents/hsg/hsg/hsg88_e.htm). The simulation does not supply laboratory operating or safety guidance.

## Build

### Windows (MSVC 14.38 Release `/MD` — required for UE 5.9)

```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.38
cmake -S . -B build/msvc_win64 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL
cmake --build build/msvc_win64 -j 4
ctest --test-dir build/msvc_win64 --output-on-failure
if not exist lib\Win64 mkdir lib\Win64
copy /Y build\msvc_win64\ChemSimCore.lib lib\Win64\ChemSimCore.lib
dumpbin /directives lib\Win64\ChemSimCore.lib > build\directives.txt
findstr /I MSVCRTD build\directives.txt && exit /b 1
findstr /I /C:"DEFAULTLIB:MSVCRT" build\directives.txt
```

The Release test suite covers 92 legacy cases, 57 generalized inorganic cases, 87 organic and condition cases and 12 integration cases. The original 15,820 assertions remain intact. Run the executables from this directory to see the timing lines and C ABI result directly.

```bat
build\msvc_win64\chemsim_tests.exe --test-suite-exclude=v3-*
build\msvc_win64\chemsim_tests.exe
build\msvc_win64\chemsim_abi.exe
```

The UE module links the static library. A separate shared library is built for the pure-C test. A standalone client can provide an absolute UTF-8 data directory or pass the original two JSON strings to the memory constructor. The portable targets require C++20 with C99 for the ABI test. Use `-DBUILD_TESTING=OFF` for a library-only cross-build.

## Calling convention

Create returns null on failure. Reset each nonnegative vessel ID before use. The original reset, dose, heat, tick and snapshot calls return 1 on success. Later status calls generally use 0 for success. Consult the individual declarations for tri-state, bitmask and text results. The equation buffer includes the terminating null. Serialize access per handle. Read snapshots after doses or ticks. Heating adds energy immediately. Tick advances cooling, gas clearance and slow reactions. Destroy the handle once.

Use catalog IDs or formula aliases. Gram doses use the listed commercial mass fraction or dry solid. For volume doses, commercial liquids use their listed density. For compatibility, an unsuffixed volume call on a soluble solid still represents a prepared 1 M reference solution. Use `-1M` for an explicit standard such as `HCl-1M`. Reference solutions use an estimated density of 1.05 g/mL. The cabinet never dispenses these standards. Hazards are combinable bits. The RGB snapshot channels are calibrated as natural optical depths at a 1 cm reference in the real-time renderer. Use exp(-tau * path_cm / RefCm) per phase, RefCm = 1 cm when coordinates are in world centimetres. The vessel profile sets the actual path. Do not apply ln(10) a second time or normalize by vessel diameter. This display convention is separate from decadic spectrophotometer readings.

## Aqueous readouts and career calls

Liquid volumes are additive, with negligible displacement by dissolved solids. The H and OH ledger entries represent titratable equivalents. The pH readout uses the solved hydrogen activity. Empty or dry vessels use a placeholder pH of 7. Rounded aquo hydrolysis constants use [USGS PHREEQC MINTEQ v4](https://github.com/usgs-coupled/phreeqc3/blob/master/database/minteq.v4.dat). The mouth NO2 and oxygen counters describe downstream conversion of emitted NO.

Stage contracts.json alongside reagents.json for Career. Missing contracts
produce an empty list. Career setup, evaluation and list output use zero for success.
Flame color uses the most abundant supported free ion with concentration-based
intensity. Composition exposes species as id/moles records, ph, temperature_c,
volume_litres and last_equation. It includes internal analytical totals and
cumulative gas counters, so keep this diagnostic view hidden during mysteries.

Setup replaces the vessel and binds its contract until reset. Evaluation
requires that binding. Forensic guesses ignore ASCII case and whitespace.
Synthesis accepts a null guess. Yield is capped at the goal. The educational
purity estimate compares product moles to product plus non-spectator inventory,
excluding water. NaCl counts paired Na and Cl. Below the purity threshold,
yield points scale by purity divided by the threshold. A missed pH window
scores zero. Foam and plume are transient visual estimates.

## Career and journal API additions

The existing snapshot layout remains 160 bytes. All three functions use the original simulation handle and vessel ID.

- chemsim_vessel_discovery_utf8 reads a zero-based, ordered list of unique equations since reset or contract setup. Return 0 means success, 1 means end of list and -1 means invalid input or insufficient space. Reset the caller's cursor on a new sample.
- chemsim_contract_evaluate_details accepts an optional output for measured purity, as a fraction. The old evaluation entry point delegates to it. The optional yield_tolerance field accepts 0 through 0.05 and applies only to scoring. The measured yield and minimum purity are unchanged.
- chemsim_vessel_milestones returns the latched ChemMilestone bit mask. Loading another sample clears it. The host deduplicates achievements across samples and owns Credits, inventory and saves.

## Bench instruments

- `chemsim_vessel_configure` sets an optional liquid capacity in mL and enables gradual glucose dissolution when requested. These settings survive vessel reset and contract setup. A dose or contract setup that exceeds the configured capacity leaves the previous sample intact.
- `chemsim_vessel_tick_controlled` advances the usual simulation with optional power-limited heating and a stir setting from 0 to 1. A dry vessel keeps passive cooling and undissolved solids. The heating control can hold a setpoint or allow passive cooling toward it, and stirring raises the configured glucose dissolution rate. Both functions return 1 on success and 0 on rejection.

## Separation and contract readouts

- `chemsim_filter_ml` moves a measured aqueous fraction between two vessels. The sediment, gas counters and surface coatings stay at the source. It rejects incompatible phases, indicators and capacity overflow.
- `chemsim_filter_recover` moves all filtrate into a clean receiver and transfers supported solids and the task binding to a clean watch glass. The output is dry mass in grams.
- `chemsim_distill_water_ml` models ideal, isothermal water recovery from sodium chloride solution. It returns the cumulative mL recovered since setup. Progress requires both recovered volume and the intended residual concentration.
- `chemsim_vessel_add_milled_sample` adds a ground glucose portion in grams. Milling affects dissolution and task credit. The host owns the stock transaction.

The four mutation calls return 1 on success and 0 on rejection. Rejection preserves the vessels and output arguments.

`chemsim_contract_assay` is a read-only query for the bound synthesis task. It returns 0 on success. It reports target species mass and goal in g, measured molarity and goal in mol/L, and non-spectator impurities in mmol. A negative measured molarity means it does not apply. The UI computes signed differences and uses the core's evaluation for the score. Purity is a teaching metric based on simulated moles. It is undefined for a blank sample.

## Additional measurements and cases

The evidence getter returns a bit mask. Existing status conventions and struct layouts remain unchanged.

- The supply list returns IDs, labels, phases and containers. The legacy
  molarity field is zero. Cabinet stock uses the catalog phase directly.
  `-supply` volume calls are valid for liquids and solutions. Solid jars
  require grams. Both dosing orders work with water. Only iodine and phenol
  currently model a finite aqueous saturation limit among the 17 converted
  reagents. Dry volume and heap size are estimates. A dry dose uses the
  solid layer's colour and morphology with zero chemical precipitate height.
- `optics` and `products` map species IDs to RGB extinction coefficients
  and a set of bands. Each band contains center in nm, Gaussian standard
  deviation in nm, and peak molar absorptivity. The spectrum uses a 1 cm
  reference path and additive decadic absorbance with no display clipping.
  The first and last bins are 380 and 750 nm. A blank has zero peak and
  zero wavelength. UV–Vis measurements and the three-channel rendering
  share species concentrations. The spectral bands approximate the response for the simulation and
  carry no experimental calibration.
- Start a titration with a nonempty vessel. Only successful instrument
  doses or calibrated pipette transfers append measurements. A zero start
  flag clears the trace. Read the summary with a null points pointer,
  then allocate the returned count. A negative endpoint means no interior
  maximum in the measured absolute slope. Traces compact older points
  after 8192 samples and keep recent drops at full resolution.
- Chapter, unlock threshold, reagent hints and required evidence are public.
  Use `chemsim_career_start` to check the mode and unlock threshold before
  starting a career job. The previous setup function remains available
  for isolated simulation work. The public API hides the recipe, target
  test product and forensic answers.
  A qualifying precipitate and an actual separation are independent
  requirements. A full recovery transfers the multi-ion assignment to
  the filtrate and a collection assignment to the dish.
- Dispatch generation accepts a 64-bit seed and tiers 1–3. The brief
  contains only a case code, tier, suggested methods, budget and volume.
  Aliquots and residues inherit blind provenance until reset. Grade only
  once on submission in the client. The pure grading function accepts a
  comma-separated ion list. Its mask indexes submitted tokens in order.
  Accuracy contributes up to 70 points. Economy and safety each add up
  to 15. Time is validated but has no speed bonus. Correct identifications
  pay tier × score XP and half that number in credits, rounded down.
