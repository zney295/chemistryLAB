# ChemSimCore

Engine-agnostic C++20 chemistry simulation core behind an additive-only **C99 ABI** (`include/chemsim/chemsim_c_api.h`, **50 exported functions**, **22-field** `ChemVesselVisualSnapshot`, **87/87 tests & 15,576 assertions PASS**).

## Build

### Windows (MSVC 14.38 Release `/MD` — required for UE 5.9)

```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.38
cmake -S . -B build/msvc_win64 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL
cmake --build build/msvc_win64 -j 4
ctest --test-dir build/msvc_win64 --output-on-failure
if not exist lib\Win64 mkdir lib\Win64
copy /Y build\msvc_win64\ChemSimCore.lib lib\Win64\ChemSimCore.lib
```

### Portable CMake / Clang build

```powershell
cmake -S . -B build/pc -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release
cmake --build build/pc
ctest --test-dir build/pc --output-on-failure
```

Use `include/chemsim/chemsim_c_api.h` from C99 or C++. On Windows stage `ChemSimCore.dll` (or link `lib/Win64/ChemSimCore.lib` with `/MD`) alongside `data/reagents.json` and `data/contracts.json` (synced byte-for-byte to `../UnrealProject/ChemSimData/`). Pass the absolute UTF-8 path of the directory containing `reagents.json` to `chemsim_create`, or use `chemsim_create_from_memory` for packaged UFS builds. Build with `-DBUILD_TESTING=OFF` for library-only cross-compilation.

## Calling convention

Create returns null on failure. Reset each nonnegative vessel ID before use. The original integer calls return 1 on success and 0 on failure, including insufficient buffer length. The equation buffer includes the terminating null. Serialize access per handle. Read snapshots after doses or ticks. Heating adds energy immediately. Tick advances cooling, gas clearance and slow reactions. Destroy the handle once.

Use catalog IDs or formula aliases. Gram doses use the listed commercial mass fraction or dry solid. For volume doses, commercial liquids use their listed density. Soluble dry reagents default to 1 M. Append -1M to request an aqueous stock explicitly, including HCl-1M. Stock density is estimated at 1.05 g/mL. Hazards are combinable bits. The RGB snapshot channels are calibrated as natural optical depths at a 1 cm reference in the real-time renderer. Use exp(-tau * path_cm / RefCm) per phase, RefCm = 1 cm when coordinates are in world centimetres. The vessel profile sets the actual path. Do not apply ln(10) a second time or normalize by vessel diameter. This display convention is separate from decadic spectrophotometer readings.

## Scope

Educational model. Concentrations use additive liquid volumes with negligible dissolved-solid displacement. The charge solver uses analytical totals and ideal activities. H and OH inventory entries represent titratable equivalents for stoichiometry, separate from the free hydrogen concentration computed from electroneutrality. Precipitation uses sequential concentration products and selected dissolution pathways. This does not solve simultaneous mineral equilibria. Gas inventory entries count cumulative emissions. The mouth NO2 and air oxygen counters describe downstream conversion of emitted NO.

Heat capacities, dilution heat, rate laws, indicator spectra, scattering and coating coverage are estimates. The model omits boiling, evaporation, nonideal activities and general liquid-liquid partitioning. The ester forms a separate layer immediately. Empty and dry vessels report a placeholder pH of 7. The library is intended for simulation, with no laboratory operating or safety use.
## Phase 3

Stage contracts.json alongside reagents.json for Career. Missing contracts
produce an empty list. All five Phase 3 calls return zero for success and
nonzero for errors, including insufficient space for the terminating NUL.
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

## Phase 4A measurements and cases

The public header declares the original 30 calls and 12 additions. New status
calls use zero for success. The evidence getter returns a bit mask. Old
success conventions and struct layouts are unchanged. Build the static
library for the UE module with MSVC 14.38, CMake Release and
`CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL` (/MD). Copy both catalogs
byte for byte to `UnrealProject/ChemSimData`.

- The supply list returns stable IDs, labels, containers and prepared stock
  molarity. Use the ID for a weighed dry sample. Append `-supply` to a
  volume dose to use the prepared stock concentration on the label.
  The unsuffixed volume convention remains available to existing clients.
  `phase` refers to the substance, while `supplied_phase` distinguishes a
  prepared solution of a solid. Solubility classes are descriptive.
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
