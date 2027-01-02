#include "chemsim/chemsim_c_api.h"
#include <string.h>
#include <math.h>
#include <stdio.h>

static int gas_abi(ChemLabSim *sim) {
  static const struct {
    const char *formula, *liquid, *reagent;
    double ml, grams, extra_ml;
    int method, splint;
  } cases[] = {
    {"H2","HCl-1M","Zn",4,.2,0,CHEM_GAS_DOWNWARD_AIR,CHEM_SPLINT_POP},
    {"O2","H2O2-1M","KI",4,0,1,CHEM_GAS_WATER_DISPLACEMENT,CHEM_SPLINT_RELIGHT},
    {"CO2","vinegar","eggshell",20,.1,0,CHEM_GAS_UPWARD_AIR,CHEM_SPLINT_EXTINGUISH},
    {"Cl2","KMnO4","HCl-1M",1,0,8,CHEM_GAS_UPWARD_AIR,CHEM_SPLINT_TOXIC_CLOUD},
    {"NO2","nitric-acid","Cu",10,.05,0,CHEM_GAS_UPWARD_AIR,CHEM_SPLINT_TOXIC_CLOUD},
    {"NH3","ammonia","NaOH",5,0,1,CHEM_GAS_DOWNWARD_AIR,CHEM_SPLINT_TOXIC_CLOUD}
  };
  ChemGasTrapState a;
  ChemSurfaceState surface;
  int32_t result = -1;
  size_t i;
  /* Compile-time layout check for C99, including builds with NDEBUG. */
  typedef char gas_layout_check[
      sizeof a == 80 && offsetof(ChemGasTrapState,molar_mass) == 16 &&
      offsetof(ChemGasTrapState,gas_rgb) == 48 && offsetof(ChemGasTrapState,purity) == 60 &&
      offsetof(ChemGasTrapState,method) == 64 && offsetof(ChemGasTrapState,wrong_density) == 76 ? 1 : -1];
  (void)sizeof(gas_layout_check);
  for (i=0; i<sizeof cases / sizeof cases[0]; ++i) {
    const int method = cases[i].method;
    const int soluble = cases[i].splint == CHEM_SPLINT_TOXIC_CLOUD;
    const int rejected = soluble ? CHEM_GAS_WATER_DISPLACEMENT :
        (method == CHEM_GAS_DOWNWARD_AIR ? CHEM_GAS_UPWARD_AIR : CHEM_GAS_DOWNWARD_AIR);
    if (!chemsim_vessel_reset(sim,1,25) || !chemsim_vessel_reset(sim,2,25) ||
        chemsim_gas_collect_step(sim,1,2,CHEM_GAS_NONE,0,&a) || a.sealed || a.collected_ml ||
        a.gas_formula[0] || a.method || chemsim_gas_test_splint(sim,2,0,&result) ||
        result != CHEM_SPLINT_NONE || chemsim_vessel_set_sealed(sim,1,1) ||
        !chemsim_vessel_dose_volume_ml(sim,1,cases[i].liquid,cases[i].ml)) return 0;
    if (cases[i].grams > 0) {
      if (!chemsim_vessel_add_reagent(sim,1,cases[i].reagent,cases[i].grams)) return 0;
    } else if (!chemsim_vessel_dose_volume_ml(sim,1,cases[i].reagent,cases[i].extra_ml)) return 0;
    if (!chemsim_vessel_tick(sim,1,.5,25,1) ||
        !chemsim_vessel_get_surface_state(sim,1,&surface) || !(surface.flags & CHEM_NARROW_WARNING) ||
        chemsim_gas_collect_step(sim,1,2,rejected,.001,&a) || !a.sealed || a.collected_moles ||
        a.water_absorbed != soluble || a.wrong_density != !soluble ||
        chemsim_gas_collect_step(sim,1,2,method,1,&a) || strcmp(a.gas_formula,cases[i].formula) ||
        a.method != method || a.water_absorbed || a.wrong_density || a.collected_ml <= 0 ||
        a.collected_ml > a.capacity_ml || a.purity != 1 ||
        chemsim_gas_test_splint(sim,2,1,&result) || result != cases[i].splint) return 0;
  }
  return chemsim_vessel_set_sealed(NULL,1,1) != 0 &&
         chemsim_gas_collect_step(sim,1,2,CHEM_GAS_UPWARD_AIR,-1,&a) != 0 &&
         chemsim_gas_test_splint(sim,2,1,NULL) != 0;
}

/* Exercise the actual exported C symbols. These checks stay active in Release. */
#define V3_CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"v3 ABI failed at line %d: %s\n",__LINE__,#expr); return 0; \
  } } while (0)
static int v3_abi(ChemLabSim *sim) {
  char json[32768], small[3]={'x','x','x'};
  float ir[361];
  int32_t mode=-1, atmosphere=-1, uv=-1, bottom=-1;
  double pressure=-1, temp=-1, ml=-1;
  ChemVesselVisualSnapshot before, after;
  ChemLabSim *clone;
  int i;
  /* C99 compile-time guard, including all 22 frozen field offsets. */
  typedef char snapshot_layout_check[
    sizeof(ChemVesselVisualSnapshot)==160 &&
    offsetof(ChemVesselVisualSnapshot,liquid_volume_litres)==0 &&
    offsetof(ChemVesselVisualSnapshot,solid_volume_litres)==8 &&
    offsetof(ChemVesselVisualSnapshot,temperature_c)==16 &&
    offsetof(ChemVesselVisualSnapshot,ph)==24 &&
    offsetof(ChemVesselVisualSnapshot,ionic_strength_molar)==32 &&
    offsetof(ChemVesselVisualSnapshot,absorbance_rgb)==40 &&
    offsetof(ChemVesselVisualSnapshot,scatter_tint_rgb)==52 &&
    offsetof(ChemVesselVisualSnapshot,turbidity)==64 &&
    offsetof(ChemVesselVisualSnapshot,viscosity_cp)==68 &&
    offsetof(ChemVesselVisualSnapshot,refractive_index)==72 &&
    offsetof(ChemVesselVisualSnapshot,organic_layer_fraction)==76 &&
    offsetof(ChemVesselVisualSnapshot,organic_absorbance_rgb)==80 &&
    offsetof(ChemVesselVisualSnapshot,precipitate_height_m)==92 &&
    offsetof(ChemVesselVisualSnapshot,precipitate_rgb)==96 &&
    offsetof(ChemVesselVisualSnapshot,precipitate_morphology)==108 &&
    offsetof(ChemVesselVisualSnapshot,metal_coating_coverage)==112 &&
    offsetof(ChemVesselVisualSnapshot,metal_coating_rgb)==116 &&
    offsetof(ChemVesselVisualSnapshot,silver_mirror_coverage)==128 &&
    offsetof(ChemVesselVisualSnapshot,bubble_rate_hz)==132 &&
    offsetof(ChemVesselVisualSnapshot,gas_plume_rgb)==136 &&
    offsetof(ChemVesselVisualSnapshot,gas_plume_opacity)==148 &&
    offsetof(ChemVesselVisualSnapshot,hazard_flags)==152 ? 1 : -1];
  (void)sizeof(snapshot_layout_check);
  V3_CHECK(chemsim_vessel_reset(sim,10,25)==1);
  V3_CHECK(chemsim_vessel_get_conditions(sim,10,&mode,&atmosphere,&pressure,&uv)==0);
  V3_CHECK(mode==CHEM_APPARATUS_OPEN && atmosphere==CHEM_ATMOSPHERE_AIR && pressure==1 && !uv);
  V3_CHECK(chemsim_vessel_set_conditions(sim,10,CHEM_APPARATUS_REFLUX,CHEM_ATMOSPHERE_NITROGEN,.8,1)==0);
  V3_CHECK(chemsim_vessel_set_conditions(sim,10,0,0,NAN,0)==1);
  V3_CHECK(chemsim_vessel_set_conditions(sim,10,0,0,0,0)==1);
  V3_CHECK(chemsim_vessel_set_conditions(sim,10,4,0,1,0)==1);
  V3_CHECK(chemsim_vessel_set_conditions(sim,10,0,-1,1,0)==1);
  V3_CHECK(chemsim_vessel_set_conditions(sim,10,0,0,1,2)==1);
  V3_CHECK(chemsim_vessel_get_conditions(sim,10,NULL,&atmosphere,&pressure,&uv)==1);
  V3_CHECK(chemsim_vessel_get_conditions(sim,10,&mode,&atmosphere,&pressure,&uv)==0);
  V3_CHECK(mode==CHEM_APPARATUS_REFLUX && atmosphere==CHEM_ATMOSPHERE_NITROGEN && pressure==.8 && uv==1);
  V3_CHECK(chemsim_vessel_dose_volume_ml(sim,10,"ethanol",10)==1);
  V3_CHECK(chemsim_vessel_get_ir_spectrum(sim,10,361,ir,json,sizeof json)==0);
  V3_CHECK(strstr(json,"O-H") && strstr(json,"3350") && ir[65]<ir[0]);
  for (i=0;i<361;++i) V3_CHECK(ir[i]>=0 && ir[i]<=100);
  V3_CHECK(chemsim_vessel_get_ir_spectrum(sim,10,361,ir,NULL,0)==0);
  ir[0]=-1;
  V3_CHECK(chemsim_vessel_get_ir_spectrum(sim,10,361,ir,small,2)==1);
  V3_CHECK(!small[0] && small[2]=='x' && ir[0]==-1);
  V3_CHECK(chemsim_vessel_get_ir_spectrum(sim,10,1,ir,NULL,0)==1);
  V3_CHECK(chemsim_vessel_get_ir_spectrum(sim,10,65537,ir,NULL,0)==1);
  V3_CHECK(chemsim_vessel_get_ir_spectrum(sim,10,361,NULL,NULL,0)==1);
  V3_CHECK(chemsim_vessel_run_tlc(sim,10,.25,CHEM_TLC_NONE,json,sizeof json)==0);
  V3_CHECK(strstr(json,"EtOH") && strstr(json,"\"rf\"") && strstr(json,"\"kmno4_stain\":true"));
  V3_CHECK(chemsim_vessel_run_tlc(sim,10,1.1,CHEM_TLC_ACIDIC,json,sizeof json)==1 && !json[0]);
  V3_CHECK(chemsim_vessel_run_tlc(sim,10,NAN,CHEM_TLC_BASIC,json,sizeof json)==1);
  V3_CHECK(chemsim_vessel_run_tlc(sim,10,.5,3,json,sizeof json)==1);
  V3_CHECK(chemsim_organic_perceive_smiles_json_utf8("N[C@@H](C)C(=O)O",json,sizeof json)==0);
  V3_CHECK(strstr(json,"\"descriptor\":\"S\"") && strstr(json,"C3H7NO2") &&
           strstr(json,"canonical_smiles") && strstr(json,"logP") && strstr(json,"ir_peaks"));
  V3_CHECK(chemsim_organic_perceive_smiles_json_utf8("Cl/C=C/Cl",json,sizeof json)==0);
  V3_CHECK(strstr(json,"\"descriptor\":\"E\""));
  V3_CHECK(chemsim_organic_perceive_smiles_json_utf8("OCC",json,sizeof json)==0);
  V3_CHECK(strstr(json,"\"bp_c\":78.37"));
  V3_CHECK(chemsim_organic_perceive_smiles_json_utf8("C1C",json,sizeof json)==1 && !json[0]);
  V3_CHECK(chemsim_organic_perceive_smiles_json_utf8("CCO",small,2)==1 && !small[0] && small[2]=='x');
  V3_CHECK(chemsim_organic_perceive_smiles_json_utf8(NULL,json,sizeof json)==1);
  V3_CHECK(chemsim_vessel_reset(sim,11,25) && chemsim_vessel_reset(sim,12,25));
  V3_CHECK(chemsim_vessel_distill_step(sim,10,11,500,30,&temp,&ml)==0 && ml==0 && temp<78.4);
  V3_CHECK(chemsim_vessel_set_conditions(sim,10,CHEM_APPARATUS_DISTILL_FRAC,CHEM_ATMOSPHERE_ARGON,1,0)==0);
  V3_CHECK(chemsim_vessel_distill_step(sim,10,11,100,20,&temp,&ml)==0 && ml>0 && temp>77);
  V3_CHECK(chemsim_vessel_get_visual_snapshot(sim,11,&after) && fabs(1000*after.liquid_volume_litres-ml)<1e-8);
  V3_CHECK(chemsim_vessel_get_visual_snapshot(sim,10,&before));
  V3_CHECK(chemsim_vessel_distill_step(sim,10,10,1,1,&temp,&ml)==1);
  V3_CHECK(chemsim_vessel_distill_step(sim,10,11,1,-1,&temp,&ml)==1);
  V3_CHECK(chemsim_vessel_distill_step(sim,10,11,NAN,1,&temp,&ml)==1);
  V3_CHECK(chemsim_vessel_distill_step(sim,10,11,1,1,NULL,&ml)==1);
  V3_CHECK(chemsim_vessel_get_visual_snapshot(sim,10,&after));
  V3_CHECK(before.liquid_volume_litres==after.liquid_volume_litres && before.temperature_c==after.temperature_c);
  V3_CHECK(chemsim_vessel_reset(sim,10,25) && chemsim_vessel_reset(sim,11,25));
  V3_CHECK(chemsim_vessel_dose_volume_ml(sim,10,"water",10) &&
           chemsim_vessel_dose_volume_ml(sim,10,"DCM",5) &&
           chemsim_vessel_add_reagent(sim,10,"naphthalene",.02));
  clone=chemsim_clone(sim);
  V3_CHECK(clone!=NULL);
  V3_CHECK(chemsim_vessel_extract_lle(sim,10,11,11,&bottom)==1);
  V3_CHECK(chemsim_vessel_extract_lle(sim,10,11,42,&bottom)==1);
  V3_CHECK(chemsim_vessel_extract_lle(sim,10,11,12,NULL)==1);
  V3_CHECK(chemsim_vessel_configure(sim,11,1,0));
  V3_CHECK(chemsim_vessel_extract_lle(sim,10,11,12,&bottom)==1 && bottom==-1);
  V3_CHECK(chemsim_vessel_configure(sim,11,50,0));
  V3_CHECK(chemsim_vessel_extract_lle(sim,10,11,12,&bottom)==0 && bottom==1);
  V3_CHECK(chemsim_vessel_get_visual_snapshot(sim,10,&after) && after.liquid_volume_litres<1e-12);
  V3_CHECK(chemsim_vessel_get_visual_snapshot(sim,11,&after) && fabs(after.liquid_volume_litres-.005)<1e-9);
  V3_CHECK(chemsim_vessel_get_visual_snapshot(sim,12,&after) && fabs(after.liquid_volume_litres-.01)<1e-9);
  V3_CHECK(chemsim_vessel_get_visual_snapshot(clone,10,&before) && fabs(before.liquid_volume_litres-.015)<1e-9);
  chemsim_destroy(clone);
  V3_CHECK(chemsim_endless_generate(sim,42,1,10,json,sizeof json)==0);
  V3_CHECK(chemsim_vessel_run_tlc(sim,10,.5,0,json,sizeof json)==1 && !json[0]);
  V3_CHECK(chemsim_vessel_get_ir_spectrum(sim,10,361,ir,json,sizeof json)==1 && !json[0]);
  return 1;
}
#undef V3_CHECK

int main(void) {
  ChemLabSim *sim = chemsim_create("data");
  ChemVesselVisualSnapshot v;
  int ok = !chemsim_create_from_memory(NULL, NULL) && sim && chemsim_vessel_reset(sim, 1, 25) &&
           chemsim_vessel_dose_volume_ml(sim, 1, "water", 100) &&
           chemsim_vessel_get_visual_snapshot(sim, 1, &v) &&
           chemsim_vessel_take_flashes(sim, 1) == 0 && v.liquid_volume_litres == 0.1 && sizeof v == 160;
  char buf[16384];
  float rgb[3], intensity;
  double score;
  ok = ok && !chemsim_contract_list_json_utf8(sim, buf, sizeof buf) &&
       strstr(buf, "golden-rain") &&
       !chemsim_contract_setup_vessel(sim, 1, "unknown-silver") &&
       !chemsim_contract_evaluate(sim, 1, "unknown-silver", "Ag+", &score, buf,
                                  sizeof buf) &&
       score == 100 && !chemsim_contract_setup_vessel(sim, 1, "golden-rain") &&
       chemsim_vessel_dose_volume_ml(sim, 1, "KI", 20) &&
       chemsim_vessel_get_visual_snapshot(sim, 1, &v) &&
       v.precipitate_morphology == CHEM_MORPH_CRYSTALLINE &&
       !chemsim_vessel_get_flame_rgb(sim, 1, rgb, &intensity) &&
       intensity > 0 && rgb[2] == 1 &&
       !chemsim_vessel_get_composition_json_utf8(sim, 1, buf, sizeof buf) &&
       strstr(buf, "PbI2") &&
       !chemsim_contract_evaluate(sim, 1, "golden-rain", NULL, &score, buf,
                                  sizeof buf) &&
       score == 100 && (chemsim_vessel_milestones(sim, 1) & CHEM_GOLDEN_RAIN) &&
       !chemsim_vessel_discovery_utf8(sim, 1, 0, buf, sizeof buf) &&
       strstr(buf, "PbI2");
  double purity = 0;
  ok = ok && !chemsim_contract_evaluate_details(sim, 1, "golden-rain", NULL,
          &score, buf, sizeof buf, &purity) && purity > .9 && purity <= 1;
  uint32_t bit = 0;
  ok = ok && !chemsim_vessel_flame_test(sim, 1, rgb, &intensity, &bit) &&
       bit == CHEM_FLAME_K;
  ok = ok && chemsim_vessel_reset(sim, 1, 25) &&
       chemsim_vessel_configure(sim, 1, 20, 1) &&
       chemsim_vessel_dose_volume_ml(sim, 1, "water", 20) &&
       !chemsim_vessel_dose_volume_ml(sim, 1, "water", .05) &&
       chemsim_vessel_tick_controlled(sim, 1, 1, 25, 0, 45, 250, 1) &&
       chemsim_vessel_get_visual_snapshot(sim, 1, &v) &&
       v.temperature_c > 25 && v.temperature_c <= 45;
  ok = ok && chemsim_vessel_configure(sim,1,250,0) && !chemsim_contract_setup_vessel(sim,1,"glucose-standard") &&
       !chemsim_contract_evaluate_details(sim,1,"glucose-standard",NULL,&score,buf,sizeof buf,&purity) &&
       score == 0 && purity == 0;
  double mass, target, concentration, goal, impurities;
  ok = ok && !chemsim_contract_assay(sim,1,"glucose-standard",&mass,&target,
                                     &concentration,&goal,&impurities) &&
       mass == 0 && target > .9 && concentration == 0 && goal == .05 && impurities == 0;
  ok = ok && chemsim_vessel_reset(sim,2,25) && chemsim_filter_ml(sim,1,sim,2,10) &&
       chemsim_vessel_get_visual_snapshot(sim,2,&v) && v.liquid_volume_litres==.01 &&
       !chemsim_filter_ml(sim,1,sim,1,10);
  ok = ok && !chemsim_contract_setup_vessel(sim,1,"chalk-filter") &&
       chemsim_vessel_reset(sim,2,25) && chemsim_vessel_reset(sim,3,25) &&
       chemsim_filter_recover(sim,1,sim,2,sim,3,&mass) && mass>.49 && mass<.51;
  ok = ok && !chemsim_contract_setup_vessel(sim,1,"brine-recovery") &&
       chemsim_vessel_reset(sim,2,25) && chemsim_distill_water_ml(sim,1,sim,2,10,&goal) && goal==10;
  ok = ok && !chemsim_contract_setup_vessel(sim,1,"fine-glucose") &&
       chemsim_vessel_add_milled_sample(sim,1,"glucose",1.8);
  ChemContractGrade grade = {0};
  ok = ok && !chemsim_contract_grade(sim,1,"fine-glucose",NULL,0,&grade) &&
       (grade.applicable & CHEM_MILLING) && grade.safety_points == 25;
  ok = ok && chemsim_equation_groups("H+ + OH- -> H2O") == CHEM_ACID_BASE &&
       !chemsim_liquid_rgb(&v,rgb);
  ChemLabSim *practice = chemsim_clone(sim);
  ok = ok && practice && chemsim_vessel_reset(practice,1,25) &&
       !chemsim_contract_grade(sim,1,"fine-glucose",NULL,0,&grade) &&
       (grade.passed & CHEM_MILLING);
  chemsim_destroy(practice);
  ok = ok && !chemsim_uvvis_reference_json_utf8(sim,buf,sizeof buf) && strstr(buf,"480");
  ChemTitrationSummary curve;
  ChemTitrationPoint points[2];
  ChemEndlessGrade endless;
  float spectrum[371], peak, height;
  ok = ok && !chemsim_supply_list_json_utf8(sim,buf,sizeof buf) && strstr(buf,"KSCN") &&
       !chemsim_titration_start(sim,1,1) && !chemsim_instrument_dose_ml(sim,1,"NaOH",.05) &&
       !chemsim_titration_read(sim,1,&curve,points,2) && curve.count==2 &&
       !chemsim_vessel_get_uvvis_spectrum(sim,1,371,spectrum,&peak,&height) &&
       !chemsim_observe(sim,1,CHEM_SCAN) && (chemsim_evidence(sim,1)&CHEM_SCAN) &&
       !chemsim_endless_generate(sim,42,3,1,buf,sizeof buf) && !strstr(buf,"answer") &&
       !chemsim_endless_evaluate(sim,42,3,"X",0,0,0,&endless) && endless.score==0;
  ok = ok && chemsim_career_start(sim,1,"case-01",0,0,1) &&
       !chemsim_career_start(sim,1,"case-01",12,0,1);
  ok = ok && chemsim_vessel_reset(sim,1,22) && chemsim_vessel_dose_volume_ml(sim,1,"vinegar",20)
       && chemsim_vessel_add_reagent(sim,1,"eggshell",.1) && chemsim_vessel_get_visual_snapshot(sim,1,&v)
       && v.bubble_rate_hz>0;
  ChemSurfaceState surface;
  ok = ok && sizeof surface == 32 && chemsim_vessel_reset(sim,1,22) &&
       chemsim_vessel_set_shape(sim,1,CHEM_SHAPE_OPEN) &&
       chemsim_vessel_dose_volume_ml(sim,1,"water",50) &&
       chemsim_vessel_add_reagent(sim,1,"sodium",.1) &&
       chemsim_vessel_tick(sim,1,.1,22,0) &&
       chemsim_vessel_get_surface_state(sim,1,&surface) &&
       surface.sodium_moles>0 && (surface.flags&CHEM_SURFACE_BUBBLES);
  ok = ok && gas_abi(sim);
  ok = ok && v3_abi(sim);
  ok = ok && chemsim_vessel_reset(sim,1,25) &&
       !chemsim_vessel_dose_volume_ml(sim,1,"copper-sulfate-supply",1) &&
       chemsim_vessel_add_reagent(sim,1,"copper-sulfate",.15961) &&
       chemsim_vessel_get_visual_snapshot(sim,1,&v) && v.liquid_volume_litres==0 && v.solid_volume_litres>0 &&
       chemsim_vessel_dose_volume_ml(sim,1,"water",50) &&
       chemsim_vessel_get_visual_snapshot(sim,1,&v) && v.solid_volume_litres==0 && v.absorbance_rgb[0]>0;
  ok = ok && !chemsim_endless_generate(sim,42,1,1,buf,sizeof buf) &&
       chemsim_vessel_get_composition_json_utf8(sim,1,buf,sizeof buf) &&
       !chemsim_endless_reveal(sim,1) &&
       !chemsim_vessel_get_composition_json_utf8(sim,1,buf,sizeof buf) &&
       !chemsim_contract_setup_vessel(sim,1,"unknown-iron") &&
       !chemsim_contract_grade(sim,1,"unknown-iron","SẮT(III)",0,&grade) && grade.score==100 &&
       (chemsim_equation_groups("ClO- + Cl- + 2H+ -> Cl2 + H2O") & CHEM_GAS_FORMATION);
  ok = ok && chemsim_vessel_reset(sim,1,25) &&
       chemsim_vessel_dose_volume_ml(sim,1,"water",50) &&
       chemsim_vessel_apply_heat_watts(sim,1,20000,1) &&
       chemsim_vessel_get_visual_snapshot(sim,1,&v) && v.temperature_c==100 &&
       v.liquid_volume_litres<.05 && v.bubble_rate_hz>0;
  chemsim_destroy(sim);
  return !ok;
}
