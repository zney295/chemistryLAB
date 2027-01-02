#ifndef CHEMSIM_C_API_H
#define CHEMSIM_C_API_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#if defined(_WIN32) && defined(CHEMSIM_EXPORT)
#define CHEM_API __declspec(dllexport)
#else
#define CHEM_API
#endif
typedef struct ChemLabSim ChemLabSim;
typedef enum ChemPrecipitateMorphology {
  CHEM_MORPH_NONE = 0,
  CHEM_MORPH_GELATINOUS = 1,
  CHEM_MORPH_FLOCCULENT = 2,
  CHEM_MORPH_FINE_POWDER = 3,
  CHEM_MORPH_CRYSTALLINE = 4
} ChemPrecipitateMorphology;
typedef enum ChemIndicatorId {
  CHEM_IND_NONE = 0,
  CHEM_IND_PHENOLPHTHALEIN = 1,
  CHEM_IND_METHYL_ORANGE = 2,
  CHEM_IND_BROMOTHYMOL_BLUE = 3,
  CHEM_IND_UNIVERSAL = 4
} ChemIndicatorId;
enum ChemHazard {
  CHEM_TOXIC = 1,
  CHEM_FLAMMABLE = 2,
  CHEM_OXIDIZER = 4,
  CHEM_HOT = 8,
  CHEM_CORROSIVE = 16
};
typedef struct ChemVesselVisualSnapshot {
  double liquid_volume_litres, solid_volume_litres, temperature_c, ph,
      ionic_strength_molar;
  float absorbance_rgb[3], scatter_tint_rgb[3], turbidity, viscosity_cp,
      refractive_index;
  float organic_layer_fraction, organic_absorbance_rgb[3], precipitate_height_m,
      precipitate_rgb[3];
  int32_t precipitate_morphology;
  float metal_coating_coverage, metal_coating_rgb[3], silver_mirror_coverage,
      bubble_rate_hz, gas_plume_rgb[3], gas_plume_opacity;
  int32_t hazard_flags;
} ChemVesselVisualSnapshot;
CHEM_API ChemLabSim *chemsim_create(const char *data_dir_utf8);
CHEM_API void chemsim_destroy(ChemLabSim *sim);
CHEM_API int32_t chemsim_vessel_reset(ChemLabSim *sim, int32_t vessel_id,
                                      double ambient_temp_c);
CHEM_API int32_t chemsim_vessel_add_reagent(ChemLabSim *sim, int32_t vessel_id,
                                            const char *chemical_id,
                                            double amount_grams);
CHEM_API int32_t chemsim_vessel_dose_volume_ml(ChemLabSim *sim,
                                               int32_t vessel_id,
                                               const char *chemical_id,
                                               double volume_ml);
CHEM_API int32_t chemsim_vessel_set_indicator(ChemLabSim *sim,
                                              int32_t vessel_id,
                                              int32_t indicator_id);
CHEM_API int32_t chemsim_vessel_apply_heat_watts(ChemLabSim *sim,
                                                 int32_t vessel_id,
                                                 double power_watts,
                                                 double dt_seconds);
CHEM_API int32_t chemsim_vessel_tick(ChemLabSim *sim, int32_t vessel_id,
                                     double dt_seconds, double ambient_temp_c,
                                     int32_t fume_hood_on);
CHEM_API int32_t
chemsim_vessel_get_visual_snapshot(const ChemLabSim *sim, int32_t vessel_id,
                                   ChemVesselVisualSnapshot *out_snapshot);
CHEM_API int32_t chemsim_vessel_get_last_equation_utf8(const ChemLabSim *sim,
                                                       int32_t vessel_id,
                                                       char *buf,
                                                       size_t buf_size);
/* Phase 3 calls return 0 on success and nonzero on failure.
   Buffers include the terminating NUL. Synthesis accepts a NULL guess. */
CHEM_API int32_t chemsim_vessel_get_flame_rgb(const ChemLabSim *sim, int32_t vessel_id, float out_rgb[3], float *out_intensity);
CHEM_API int32_t chemsim_vessel_get_composition_json_utf8(const ChemLabSim *sim, int32_t vessel_id, char *buf, size_t buf_size);
CHEM_API int32_t chemsim_contract_list_json_utf8(const ChemLabSim *sim, char *buf, size_t buf_size);
CHEM_API int32_t chemsim_contract_setup_vessel(ChemLabSim *sim, int32_t vessel_id, const char *contract_id);
CHEM_API int32_t chemsim_contract_evaluate(const ChemLabSim *sim, int32_t vessel_id, const char *contract_id, const char *guess_utf8, double *out_score_0_100, char *out_feedback_utf8, size_t feedback_size);
/* Unique equations since reset in reaction order. 0 success, 1 end, -1 error. */
CHEM_API int32_t chemsim_vessel_discovery_utf8(const ChemLabSim *s, int32_t id,
                                       int32_t index, char *buf, size_t size);
/* Like evaluate, with optional purity fraction (zero for forensic). */
CHEM_API int32_t chemsim_contract_evaluate_details(const ChemLabSim *s, int32_t id,
                                  const char *key, const char *guess,
                                  double *score, char *buf, size_t size,
                                  double *out_purity);
/* Latched simulation events since reset or contract setup. */
enum ChemMilestone {
  CHEM_GOLDEN_RAIN = 1,
  CHEM_COLD_DISSOLUTION = 2,
  CHEM_IODIDE_FOAM = 4,
  CHEM_SODIUM_WATER = 8,
  CHEM_POTASSIUM_WATER = 16,
  CHEM_PRECISE_NEUTRALIZATION = 32,
  CHEM_SILVER_MIRROR = 64
};
CHEM_API uint32_t chemsim_vessel_milestones(const ChemLabSim *sim, int32_t vessel_id);
/* A flame test reports the dominant visible spectrum as one stable bit.
   A zero signature means no identifiable color. No change to the sample. */
enum ChemFlameSignature {
  CHEM_FLAME_NA = 1, CHEM_FLAME_K = 2, CHEM_FLAME_CU = 4, CHEM_FLAME_SR = 8,
  CHEM_FLAME_BA = 16, CHEM_FLAME_LI = 32, CHEM_FLAME_CA = 64,
  CHEM_FLAME_ALL = 127
};
CHEM_API int32_t chemsim_vessel_flame_test(const ChemLabSim *sim, int32_t vessel_id,
                                float rgb[3], float *intensity, uint32_t *signature);
/* Optional geometry and dissolution settings persist across reset and contract setup.
   A liquid capacity of 0 means unlimited. Returns 1 on success, 0 on rejection. */
/* Transfer an aqueous aliquot between two live lab instances, retaining
   sediment, gas and surface coatings at source. Atomic, returns 1 on success. */
CHEM_API int32_t chemsim_filter_ml(ChemLabSim *source, int32_t source_id,
                                   ChemLabSim *receiver, int32_t receiver_id, double ml);
/* Gravity filtration into an empty beaker and a dry watch glass. The
   precipitate and its contract move together. Returns 1 on success. No
   containers or output values change on failure. */
CHEM_API int32_t chemsim_filter_recover(ChemLabSim *source, int32_t source_id,
                                       ChemLabSim *receiver, int32_t receiver_id,
                                       ChemLabSim *dish, int32_t dish_id, double *dry_grams);
/* Ideal closed teaching instrument for sodium chloride solutions only.
   Water transfers isothermally. Total is measured since setup, in mL.
   On failure both vessels and the output are unchanged. */
CHEM_API int32_t chemsim_distill_water_ml(ChemLabSim *source, int32_t source_id,
                                        ChemLabSim *receiver, int32_t receiver_id,
                                        double ml, double *total_ml);
/* Add a portion from the game mortar. Only the glucose granularity
   model is defined. Returns 1 on success, 0 without mutation otherwise. */
CHEM_API int32_t chemsim_vessel_add_milled_sample(ChemLabSim *sim, int32_t vessel_id,
                                                 const char *reagent_id, double grams);
CHEM_API int32_t chemsim_vessel_configure(ChemLabSim *sim, int32_t vessel_id,
                                        double liquid_capacity_ml, int32_t gradual_glucose);
/* In-game synthesis readout. Mass is the target species only, excluding
   solvent and spectators. Negative molarity means not applicable.
   Returns zero on success, leaves outputs untouched on failure. */
CHEM_API int32_t chemsim_contract_assay(const ChemLabSim *s, int32_t id, const char *key,
                                double *grams, double *goal_grams, double *molar,
                                double *goal_molar, double *impurity_mmol);
/* Adds a thermostat (zero watts disables it) and normalized stir speed [0, 1].
   Neither attachment acts on an empty vessel. Uses the same tick status as above. */
CHEM_API int32_t chemsim_vessel_tick_controlled(ChemLabSim *sim, int32_t vessel_id,
                                              double dt_seconds, double ambient_temp_c,
                                              int32_t fume_hood_on, double target_temp_c,
                                              double max_watts, double stir_fraction);
/* Read-only grading. Each set bit in applicable has a corresponding verdict.
   Safety is the existing incident-free bonus criterion, separate from sample quality.
   No answer key or identifying species are returned for unknown samples. */
enum ChemCriterion {
  CHEM_IDENTIFICATION = 1, CHEM_AMOUNT = 2, CHEM_PURITY = 4, CHEM_MOLARITY = 8,
  CHEM_PH_RANGE = 16, CHEM_MILLING = 32, CHEM_DISTILLATE = 64, CHEM_COLLECTION = 128
};
typedef struct ChemContractGrade {
  uint32_t applicable, passed;
  double score, purity, safety_points;
  double delta_mmol, delta_molar, delta_purity_pct, delta_ph, delta_ml;
} ChemContractGrade;
CHEM_API int32_t chemsim_contract_grade(const ChemLabSim *sim, int32_t vessel_id,
    const char *key, const char *guess, int32_t incident, ChemContractGrade *out);
/* Archive filters are a bit set: an observation can involve both gas and redox. */
enum ChemReactionGroup {
  CHEM_PRECIPITATION = 1, CHEM_ACID_BASE = 2, CHEM_GAS_FORMATION = 4, CHEM_REDOX = 8, CHEM_OTHER = 16
};
CHEM_API uint32_t chemsim_equation_groups(const char *equation_utf8);
/* Linear RGB transmitted by the liquid at the renderer's reference path.
   Returns zero on success. No sample colour for an empty/dry vessel. */
CHEM_API int32_t chemsim_liquid_rgb(const ChemVesselVisualSnapshot *snapshot, float rgb[3]);
/* Independent in-memory copy for guided practice. Destroy it with chemsim_destroy.
   A null source or allocation failure returns NULL without changing the source. */
CHEM_API ChemLabSim *chemsim_clone(const ChemLabSim *source);
/* Phase 4A. New status functions return zero on success.
   Samples are uniformly spaced from 380 to 750 nm inclusive, 1 cm path.
   A flat baseline has no peak (0 nm). Outputs are caller-owned. */
CHEM_API int32_t chemsim_vessel_get_uvvis_spectrum(const ChemLabSim *sim, int32_t vessel_id,
    int32_t num_bins, float *out_absorbance, float *out_peak_nm, float *out_peak_abs);
CHEM_API int32_t chemsim_uvvis_reference_json_utf8(const ChemLabSim *sim, char *buf, size_t size);
CHEM_API int32_t chemsim_supply_list_json_utf8(const ChemLabSim *sim, char *buf, size_t size);
/* Career entry point. Validate type and progression before changing a sample.
   Existing completions remain playable after a catalog change. */
CHEM_API int32_t chemsim_career_start(ChemLabSim *sim, int32_t vessel_id, const char *key,
    int32_t completed, int32_t replay, int32_t forensic);
typedef struct ChemEndlessGrade {
  int32_t score, exact, correct_mask, expected_count, identified;
  int32_t accuracy, economy, safety, credits, rank_xp;
} ChemEndlessGrade;
CHEM_API int32_t chemsim_endless_generate(ChemLabSim *sim, uint64_t seed, int32_t tier,
    int32_t vessel_id, char *out_brief_json_utf8, size_t buf_size);
CHEM_API int32_t chemsim_endless_evaluate(const ChemLabSim *sim, uint64_t seed, int32_t tier,
    const char *guess_csv_utf8, int32_t reagents_used, double elapsed_sec, int32_t incident,
    ChemEndlessGrade *out_grade);
enum ChemEvidence {
  CHEM_SCAN = 1, CHEM_FLAME = 2, CHEM_FILTER = 4, CHEM_REACTION = 8, CHEM_INDICATOR = 16
};
/* Explicit instrument actions only. Passive HUD reads never count as evidence. */
CHEM_API int32_t chemsim_observe(ChemLabSim *sim, int32_t vessel_id, uint32_t instrument);
CHEM_API uint32_t chemsim_evidence(const ChemLabSim *sim, int32_t vessel_id);
typedef struct ChemTitrationPoint { double ml, ph; } ChemTitrationPoint;
typedef struct ChemTitrationSummary {
  int32_t count, recording, indicator;
  double low_ph, high_ph, endpoint_ml, slope;
} ChemTitrationSummary;
/* Start replaces the recording and includes a zero-volume baseline. */
CHEM_API int32_t chemsim_titration_start(ChemLabSim *sim, int32_t vessel_id, int32_t start);
CHEM_API int32_t chemsim_instrument_dose_ml(ChemLabSim *sim, int32_t vessel_id,
    const char *chemical_id, double ml);
/* Clear aliquot transfer. Records a point on the receiver on success (zero).
   Failed transfers do not change either sample or its titration curve. */
CHEM_API int32_t chemsim_pipette_transfer_ml(ChemLabSim *source, int32_t from,
    ChemLabSim *receiver, int32_t to, double ml);
CHEM_API int32_t chemsim_titration_read(const ChemLabSim *sim, int32_t vessel_id,
    ChemTitrationSummary *summary, ChemTitrationPoint *points, int32_t capacity);
/* Both UTF-8 arrays must be NUL terminated. No input buffer is retained. */
CHEM_API ChemLabSim *chemsim_create_from_memory(const char *reagents_json_utf8, const char *contracts_json_utf8);
/* Returns and clears pending CHEM_SODIUM_WATER / CHEM_POTASSIUM_WATER
   flashes for this vessel. Does not consume the cumulative milestones.
   Multiple reactions of the same kind between reads coalesce into one. */
CHEM_API uint32_t chemsim_vessel_take_flashes(ChemLabSim *sim, int32_t vessel_id);
/* Phase 5B. Opt-in game vessels use finite surface kinetics. Existing
   callers keep the immediate reaction and the 160-byte optical snapshot.
   Stress flags are game events, not engineering or safety thresholds. */
enum ChemLabShape {
  CHEM_SHAPE_LEGACY=0, CHEM_SHAPE_OPEN=1, CHEM_SHAPE_NARROW=2
};
enum ChemSurfaceFlag {
  CHEM_NARROW_WARNING=1, CHEM_HYDROGEN_BREAK=2, CHEM_THERMAL_BREAK=4,
  CHEM_TOXIC_VAPOUR=8, CHEM_SURFACE_BUBBLES=16
};
typedef struct ChemSurfaceState {
  double sodium_moles;
  double potassium_moles;
  double hydrogen_moles_per_second;
  float vapour_opacity;
  uint32_t flags;
} ChemSurfaceState;
CHEM_API int32_t chemsim_vessel_set_shape(ChemLabSim *sim,int32_t vessel_id,int32_t shape);
CHEM_API int32_t chemsim_vessel_get_surface_state(const ChemLabSim *sim,int32_t vessel_id,ChemSurfaceState *out);

/* Gas collection returns zero on success. Use distinct initialized vessels.
   A zero-duration query (including CHEM_GAS_NONE) reads the trap and source
   seal without opening the line. Positive steps draw from gas already emitted
   by dosing or ticking. The seal prevents passive loss between steps.
   Volumes and moles are totals. Formula and purity describe the dominant
   captured gas (or the rejected gas and zero purity for an empty trap).
   The water model absorbs NH3, NO2 and Cl2. Splint tests are read-only. */
typedef enum ChemGasCollectionMethod {
  CHEM_GAS_NONE = 0,
  CHEM_GAS_WATER_DISPLACEMENT = 1,
  CHEM_GAS_UPWARD_AIR = 2,
  CHEM_GAS_DOWNWARD_AIR = 3
} ChemGasCollectionMethod;

typedef enum ChemSplintResult {
  CHEM_SPLINT_NONE = 0,
  CHEM_SPLINT_POP = 1,
  CHEM_SPLINT_RELIGHT = 2,
  CHEM_SPLINT_EXTINGUISH = 3,
  CHEM_SPLINT_TOXIC_CLOUD = 4
} ChemSplintResult;

typedef struct ChemGasTrapState {
  char gas_formula[16];
  double molar_mass, collected_moles, collected_ml, capacity_ml;
  float gas_rgb[3], purity;
  int32_t method, sealed, water_absorbed, wrong_density;
} ChemGasTrapState;

CHEM_API int32_t chemsim_vessel_set_sealed(ChemLabSim *sim, int32_t vessel_id, int32_t sealed);
CHEM_API int32_t chemsim_gas_collect_step(ChemLabSim *sim, int32_t source_id, int32_t trap_id,
                                          int32_t method, double dt_seconds, ChemGasTrapState *out_state);
CHEM_API int32_t chemsim_gas_test_splint(const ChemLabSim *sim, int32_t trap_id, int32_t glowing, int32_t *out_result);
/* After a dispatch grade is committed, reveal only the contract vessel.
   Aliquots and independent practice clones remain blind. Zero on success. */
CHEM_API int32_t chemsim_endless_reveal(ChemLabSim *sim, int32_t vessel_id);

/* ChemSimCore v3. All seven functions return 0 on success, 1 on error.
   An initialized vessel defaults to OPEN, AIR, 1 atm, UV off. Pressure is
   finite and in (0,100] atm. Setters reject unknown enum values. */
typedef enum ChemApparatusMode {
  CHEM_APPARATUS_OPEN = 0,
  CHEM_APPARATUS_REFLUX = 1,
  CHEM_APPARATUS_DISTILL_SIMPLE = 2,
  CHEM_APPARATUS_DISTILL_FRAC = 3
} ChemApparatusMode;
typedef enum ChemAtmosphere {
  CHEM_ATMOSPHERE_AIR = 0,
  CHEM_ATMOSPHERE_NITROGEN = 1,
  CHEM_ATMOSPHERE_ARGON = 2
} ChemAtmosphere;
typedef enum ChemTLCModifier {
  CHEM_TLC_NONE = 0,
  CHEM_TLC_ACIDIC = 1,
  CHEM_TLC_BASIC = 2
} ChemTLCModifier;

CHEM_API int32_t chemsim_vessel_set_conditions(ChemLabSim *sim, int32_t vessel_id,
    int32_t apparatus_mode, int32_t atmosphere, double pressure_atm, int32_t uv_light_on);
CHEM_API int32_t chemsim_vessel_get_conditions(const ChemLabSim *sim, int32_t vessel_id,
    int32_t *out_apparatus_mode, int32_t *out_atmosphere, double *out_pressure_atm, int32_t *out_uv_light_on);

/* IR has 2..65536 evenly spaced floats, 4000 down to 400 cm^-1 inclusive.
   Pass NULL,0 to omit just the peak array. JSON sizes include the NUL byte.
   TLC eluent is the volume fraction of ethyl acetate in hexane, in [0,1].
   Both analyses reject blind samples. JSON buffers are cleared on error. */
CHEM_API int32_t chemsim_vessel_get_ir_spectrum(const ChemLabSim *sim, int32_t vessel_id,
    int32_t num_bins, float *out_transmittance_pct, char *out_peaks_json_utf8, size_t json_size);
CHEM_API int32_t chemsim_vessel_run_tlc(const ChemLabSim *sim, int32_t vessel_id,
    double etoac_fraction, int32_t modifier, char *out_spots_json_utf8, size_t json_size);

/* Use distinct initialized vessels in one simulator. Failure is atomic.
   Reflux retains all condensate. Distillation returns this step's volume. */
CHEM_API int32_t chemsim_vessel_extract_lle(ChemLabSim *sim, int32_t funnel_id,
    int32_t org_receiver_id, int32_t aq_receiver_id, int32_t *out_organic_on_bottom);
CHEM_API int32_t chemsim_vessel_distill_step(ChemLabSim *sim, int32_t pot_id, int32_t receiver_id,
    double power_watts, double dt_seconds, double *out_head_temp_c, double *out_distilled_ml);

/* Standalone, no filesystem or simulator required. Input is NUL-terminated. */
CHEM_API int32_t chemsim_organic_perceive_smiles_json_utf8(const char *smiles, char *out_json, size_t json_size);
#ifdef __cplusplus
}
#endif
#endif
