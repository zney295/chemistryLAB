#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "state.hpp"
#include <cmath>
#include <cstring>
#include <fstream>
#include <vector>
#include <doctest.h>
#include <json.hpp>
#include <memory>
#include <type_traits>
using doctest::Approx;
static_assert(std::is_standard_layout_v<ChemVesselVisualSnapshot> &&
              sizeof(ChemVesselVisualSnapshot) == 160);
struct Lab {
  ChemLabSim *s = chemsim_create("data");
  Lab() { reset(); }
  ~Lab() { chemsim_destroy(s); }
  void reset() { REQUIRE(chemsim_vessel_reset(s, 1, 25)); }
  void ml(const char *id, double x) {
    REQUIRE(chemsim_vessel_dose_volume_ml(s, 1, id, x));
  }
  void g(const char *id, double x) {
    REQUIRE(chemsim_vessel_add_reagent(s, 1, id, x));
  }
  void tick(double t = 1, int hood = 0) {
    REQUIRE(chemsim_vessel_tick(s, 1, t, 25, hood));
  }
  void heat(double joules) {
    REQUIRE(chemsim_vessel_apply_heat_watts(s, 1, joules, 1));
  }
  double n(const char *id) { return s->vessels.at(1).get(id); }
  ChemVesselVisualSnapshot snap() {
    ChemVesselVisualSnapshot a{};
    REQUIRE(chemsim_vessel_get_visual_snapshot(s, 1, &a));
    return a;
  }
  std::string eq() {
    char buf[256];
    REQUIRE(chemsim_vessel_get_last_equation_utf8(s, 1, buf, sizeof buf));
    return buf;
  }
};
#define CASE(name) TEST_CASE_FIXTURE(Lab, name)
CASE("practice copies preserve the original sample, events and contract") {
  CHECK(chemsim_clone(nullptr) == nullptr);
  REQUIRE(!chemsim_contract_setup_vessel(s, 1, "golden-rain"));
  ml("KI", 20);
  tick();
  const auto original = snap();
  const auto equation = eq();
  std::unique_ptr<ChemLabSim, decltype(&chemsim_destroy)> copy(chemsim_clone(s), chemsim_destroy);
  REQUIRE(copy);
  CHECK(chemsim_vessel_milestones(copy.get(), 1) == chemsim_vessel_milestones(s, 1));
  REQUIRE(chemsim_vessel_reset(copy.get(), 1, 22));
  CHECK(chemsim_vessel_dose_volume_ml(copy.get(), 1, "water", 10));
  CHECK(chemsim_vessel_milestones(copy.get(), 1) == 0);
  CHECK(snap().precipitate_height_m == original.precipitate_height_m);
  CHECK(eq() == equation);
  ChemContractGrade grade{};
  REQUIRE(!chemsim_contract_grade(s, 1, "golden-rain", nullptr, 0, &grade));
  CHECK(grade.score == 100);
}
CASE("dry copper and reset") {
  CHECK(snap().liquid_volume_litres == 0);
  g("copper", 5);
  CHECK(snap().liquid_volume_litres == 0);
  CHECK(snap().solid_volume_litres > 0);
  reset();
  CHECK(snap().solid_volume_litres == 0);
}
CASE("commercial composition") {
  for (auto id : {"hydrochloric-acid", "ammonia", "hydrogen-peroxide",
                  "nitric-acid", "sulfuric-acid", "water"}) {
    reset();
    auto &r = s->catalog.at(id);
    ml(id, 10);
    CHECK(snap().liquid_volume_litres == Approx(.01));
    CHECK(n("H2O") ==
          Approx(10 * r.density *
                 (id == std::string("water") ? 1 : 1 - r.fraction) / 18.015));
    CHECK(n(r.species.back().c_str()) ==
          Approx(10 * r.density * r.fraction / r.mass));
  }
}
CASE("strong titration") {
  ml("HCl-1M", 10);
  ml("NaOH", 9.99);
  CHECK(snap().ph < 4);
  ml("NaOH", .01);
  CHECK(snap().ph == Approx(7).epsilon(.08));
  ml("NaOH", .01);
  CHECK(snap().ph > 10);
}
CASE("weak titration") {
  ml("water", 100 - 6.0052 / 1.049);
  g("acetic-acid", 6.0052);
  g("NaOH", 2);
  CHECK(snap().ph == Approx(4.76).epsilon(.001));
  g("NaOH", 2);
  CHECK(snap().liquid_volume_litres == Approx(.1));
  CHECK(snap().ph > 8.7);
  CHECK(snap().ph < 9.5);
  g("NaOH", .04);
  CHECK(snap().ph > 11);
}
CASE("salt equilibria") {
  ml("water", 100);
  g("Na2CO3", 1.0599);
  CHECK(snap().ph > 11);
  reset();
  ml("water", 100);
  g("NH4Cl", .5349);
  CHECK(snap().ph < 5.6);
  reset();
  ml("FeCl3", 10);
  CHECK(snap().ph < 2);
  reset();
  ml("H3PO4-1m", 10);
  CHECK(snap().ph < 2);
  reset();
  ml("NaCl", 10);
  CHECK(snap().ionic_strength_molar == Approx(1));
}
CASE("hydration and temperature-dependent Kw") {
  g("CaO", 1);
  ml("water", 100);
  CHECK(snap().ph > 12);
  CHECK(n("portlandite") > 0);
  reset();
  ml("water", 100);
  heat(15000);
  CHECK(snap().ph < 7);
}
CASE("excess solid consumes acid") {
  for (auto id : {"Zn", "CaCO3"}) {
    reset();
    ml("HCl-1m", 10);
    g(id, 2);
    CHECK(snap().ph > 5);
    CHECK(snap().bubble_rate_hz > 0);
    CHECK(snap().solid_volume_litres > 0);
  }
}
CASE("blue gel to ammine") {
  ml("CuSO4", 10);
  ml("NaOH", 20);
  auto a = snap();
  CHECK(a.precipitate_height_m > 0);
  CHECK(a.precipitate_morphology == CHEM_MORPH_GELATINOUS);
  CHECK(a.precipitate_rgb[2] > a.precipitate_rgb[0]);
  ml("NH3", 10);
  CHECK(snap().precipitate_height_m == 0);
  CHECK(n("ammine") == Approx(.01));
  CHECK(snap().absorbance_rgb[0] > 10);
  CHECK(snap().absorbance_rgb[0] > snap().absorbance_rgb[2]);
}
CASE("amphoteric hydroxides") {
  for (int z : {2, 3})
    for (bool acid : {true, false}) {
      reset();
      ml(z == 2 ? "ZnSO4" : "AlCl3", 10);
      ml("NaOH", 10 * z);
      CHECK(snap().precipitate_height_m > 0);
      ml(acid ? "HCl-1M" : "NaOH", 40);
      CHECK(snap().precipitate_height_m < 1e-10);
      if (!acid)
        CHECK(n(z == 2 ? "zincate" : "aluminate") == Approx(.01));
    }
}
CASE("thermal decomposition") {
  ml("CuSO4", 10);
  ml("NaOH", 20);
  heat(16000);
  CHECK(n("CuO") == Approx(.01));
  CHECK(snap().precipitate_rgb[2] < .1);
  CHECK(eq().find("CuO") != std::string::npos);
}
CASE("acid-limited permanganate") {
  for (auto id : {"KI", "FeCl2", "NaCl"}) {
    reset();
    ml("KMnO4", 10);
    ml(id, 50);
    double cl = n("Cl");
    ml("HCl-1m", 8);
    CHECK(n("H") == Approx(0));
    CHECK(n("Mn") == Approx(.001));
    CHECK(n("MnO4") == Approx(.009));
    CHECK(n("SO4") == 0);
    CHECK(n("Cl") + 2 * n("Cl2") == Approx(cl + .008));
    CHECK(n("I2") + n("Cl2") + .5 * n("Fe3") == Approx(.0025));
  }
}
CASE("copper nitrate pathways and hood") {
  for (bool dilute : {true, false}) {
    reset();
    if (dilute)
      ml("water", 100);
    ml("nitric-acid", 10);
    g("Cu", .1);
    CHECK(n(dilute ? "NO" : "NO2") > 0);
    CHECK(n(dilute ? "NO2" : "NO") == 0);
    auto a = snap();
    CHECK(a.gas_plume_rgb[0] > a.gas_plume_rgb[1]);
    CHECK(a.gas_plume_opacity > 0);
    CHECK((a.hazard_flags & CHEM_TOXIC) != 0);
    tick(5, 1);
    CHECK(snap().gas_plume_opacity < .001);
  }
}
CASE("hot sulfuric acid") {
  ml("H2SO4", 10);
  g("Cu", .2);
  CHECK(n("SO2") == 0);
  heat(5000);
  CHECK(n("SO2") > 0);
  CHECK(n("SO2") + n("SO4") == Approx(18.4 * .98 / 98.079));
}
CASE("solubility products") {
  struct Pair {
    const char *a, *b, *p;
  };
  for (auto r :
       {Pair{"AgNO3", "KI", "AgI"}, Pair{"AgNO3", "KBr", "AgBr"},
        Pair{"AgNO3", "NaCl", "AgCl"}, Pair{"BaCl2", "Na2SO4", "BaSO4"},
        Pair{"Pb(NO3)2", "KI", "PbI2"}, Pair{"CuSO4", "Na2S", "CuS"},
        Pair{"FeSO4", "Na2S", "FeS"}, Pair{"CaCl2", "Na2CO3", "calcite"},
        Pair{"FeCl3", "NaOH", "rust"}}) {
    reset();
    ml(r.a, 5);
    ml(r.b, 15);
    CHECK(n(r.p) > .0049);
    CHECK(snap().turbidity > 0);
  }
  reset();
  ml("water", 100);
  ml("AgNO3", .0001);
  ml("NaCl", .0001);
  CHECK(n("AgCl") == 0);
}

CASE("Beer Lambert optical depths") {
  ml("KMnO4", 5);
  ml("water", 5);
  auto a = snap();
  ml("water", 90);
  for (int i = 0; i < 3; i++)
    CHECK(a.absorbance_rgb[i] == Approx(10 * snap().absorbance_rgb[i]));
}
CASE("indicators") {
  for (int i = 1; i <= 4; i++) {
    reset();
    ml("HCl-1m", 5);
    REQUIRE(chemsim_vessel_set_indicator(s, 1, i));
    auto a = snap();
    ml("NaOH", 10);
    auto b = snap();
    double diff = 0;
    for (int j = 0; j < 3; j++)
      diff += std::abs(a.absorbance_rgb[j] - b.absorbance_rgb[j]);
    CHECK(diff > .25);
  }
}
CASE("thermal response") {
  for (auto id : {"NH4Cl", "NH4NO3"}) {
    reset();
    ml("water", 100);
    g(id, 5);
    double t = snap().temperature_c;
    CHECK(t < 25);
    tick(10);
    CHECK(snap().temperature_c > t);
    CHECK(snap().temperature_c < 25);
  }
  reset();
  ml("water", 100);
  ml("H2SO4", 2);
  CHECK(snap().temperature_c > 25);
  reset();
  ml("HCl-1m", 10);
  ml("NaOH", 10);
  CHECK(snap().temperature_c == Approx(25 + 573. / (12 + 21 * 4.18)));
}
CASE("silver mirror") {
  ml("AgNO3", 10);
  g("glucose", 2);
  CHECK(snap().silver_mirror_coverage == 0);
  CHECK(!(chemsim_vessel_milestones(s, 1) & CHEM_SILVER_MIRROR));
  ml("ammonia", 5);
  CHECK(snap().silver_mirror_coverage > .9);
  CHECK(n("mirror") == Approx(.01));
  CHECK((chemsim_vessel_milestones(s, 1) & CHEM_SILVER_MIRROR) != 0);
}
CASE("ester phase") {
  ml("ethanol", 10);
  ml("acetic-acid", 10);
  heat(2500);
  tick();
  CHECK(snap().organic_layer_fraction == 0);
  ml("H2SO4", 1);
  tick(10);
  CHECK(snap().organic_layer_fraction > 0);
  CHECK(snap().organic_layer_fraction < 1);
}
CASE("gas channels and coating") {
  ml("Na2S", 5);
  ml("HCl-1m", 10);
  CHECK(n("H2S") > 0);
  reset();
  ml("ammonia", 10);
  heat(900);
  tick();
  CHECK(n("NH3gas") > 0);
  reset();
  ml("hydrogen-peroxide", 10);
  g("MnO2", 1);
  tick();
  CHECK(n("O2") > 0);
  reset();
  ml("CuSO4", 10);
  g("Zn", 1);
  CHECK(snap().metal_coating_coverage > 0);
}
CASE("invalid inputs and isolated vessels") {
  CHECK_FALSE(chemsim_create("missing"));
  CHECK_FALSE(chemsim_vessel_add_reagent(s, 1, "bad", 20));
  CHECK_FALSE(chemsim_vessel_add_reagent(s, 1, "water", NAN));
  CHECK_FALSE(chemsim_vessel_set_indicator(s, 1, 5));
  CHECK_FALSE(chemsim_vessel_tick(nullptr, 1, 1, 25, 1));
  ml("HCl-1m", 10);
  ml("NaOH", 10);
  REQUIRE(chemsim_vessel_reset(s, 2, 20));
  CHECK(snap().liquid_volume_litres == Approx(.02));
  char buf[2];
  CHECK_FALSE(chemsim_vessel_get_last_equation_utf8(s, 1, buf, 2));
  CHECK(buf[0] == 0);
}
CASE("incremental hydroxide doses reserve base for free metal ions") {
  for (int z : {2, 3}) {
    reset();
    ml(z == 2 ? "ZnSO4" : "AlCl3", 10);
    for (int i = 0; i < 10 * z; i++)
      ml("NaOH", 1);
    CHECK(n(z == 2 ? "zngel" : "algel") == Approx(.01).epsilon(.001));
    ml("NaOH", 25);
    CHECK(snap().precipitate_height_m < 1e-10);
  }
}
CASE("nitric acid threshold and atmospheric oxygen") {
  for (double molarity : {5.99, 6.01}) {
    reset();
    double acid = 10 * molarity * 63.01 / (1400 * .68);
    ml("water", 10 - acid);
    ml("HNO3", acid);
    g("Cu", .05);
    CHECK(n("NO") + n("NO2") + n("NO3") == Approx(.01 * molarity));
    if (molarity < 6) {
      CHECK(n("mouthNO2") > 0);
      CHECK(n("NO") == Approx(2 * n("airO2Used")));
    } else
      CHECK(n("NO2") > 0);
  }
}

CASE("alkali metals consume water in either order") {
  for (auto metal : {"sodium", "potassium"})
    for (bool first : {true, false}) {
      reset();
      double mass = s->catalog.at(metal).mass * .02;
      if (first) {
        g(metal, mass);
        CHECK(snap().solid_volume_litres > 0);
        CHECK(n("H2") == 0);
      }
      ml("water", 10);
      if (!first)
        g(metal, mass);
      auto a = snap();
      CHECK(n("OH") == Approx(.02));
      CHECK(n("H2") == Approx(.01));
      CHECK(chemsim_vessel_milestones(s, 1) ==
            (std::string(metal) == "sodium" ? CHEM_SODIUM_WATER : CHEM_POTASSIUM_WATER));
      CHECK((a.hazard_flags & CHEM_FLAMMABLE) != 0);
      CHECK(a.bubble_rate_hz > 60);
      CHECK(a.temperature_c > 75);
      CHECK(a.ph > 12);
    }
}
CASE("golden rain, cold dissolution, iodide foam") {
  for (bool reverse : {true, false}) {
    reset();
    if (reverse)
      ml("potassium-iodide", 20);
    ml("lead-nitrate", 10);
    if (!reverse)
      ml("potassium-iodide", 20);
    auto a = snap();
    CHECK(a.precipitate_morphology == CHEM_MORPH_CRYSTALLINE);
    CHECK(a.precipitate_rgb[0] == 1);
    CHECK(a.precipitate_rgb[1] == Approx(.8));
    CHECK(a.precipitate_rgb[2] == 0);
    CHECK(n("PbI2") > .0099);
    CHECK(chemsim_vessel_milestones(s, 1) == CHEM_GOLDEN_RAIN);
    reset();
    if (reverse)
      g("ammonium-nitrate", 5);
    ml("water", 20);
    if (!reverse)
      g("ammonium-nitrate", 5);
    CHECK(snap().temperature_c < 10);
    CHECK(chemsim_vessel_milestones(s, 1) == CHEM_COLD_DISSOLUTION);
    reset();
    if (reverse)
      ml("KI", 2);
    ml("hydrogen-peroxide", 10);
    if (!reverse) {
      CHECK(n("O2") == 0);
      ml("KI", 2);
    }
    a = snap();
    CHECK(n("I") == Approx(.002));
    CHECK(n("O2") == Approx(3.33 / 68.028));
    CHECK(a.temperature_c > 60);
    CHECK((a.hazard_flags & CHEM_OXIDIZER) != 0);
    CHECK(a.bubble_rate_hz > 70);
    CHECK(a.gas_plume_opacity > .9);
    CHECK(chemsim_vessel_milestones(s, 1) == CHEM_IODIDE_FOAM);
    tick(10, 1);
    CHECK(snap().gas_plume_opacity < .001);
  }
}
CASE("flame spectra and intensity") {
  float rgb[3], power;
  REQUIRE(chemsim_vessel_get_flame_rgb(s, 1, rgb, &power) == 0);
  CHECK(power == 0);
  struct Sample {
    const char *key;
    double r, g, b;
  };
  for (auto a : {Sample{"NaCl", 1, .76, .04}, Sample{"KI", .77, .48, 1},
                 Sample{"CuSO4", .03, 1, .45}, Sample{"SrCl2", 1, .02, .08},
                 Sample{"BaCl2", .54, 1, .08}, Sample{"LiCl", .88, .01, .21},
                 Sample{"CaCl2", 1, .32, .03}}) {
    reset();
    ml(a.key, 1);
    REQUIRE(chemsim_vessel_get_flame_rgb(s, 1, rgb, &power) == 0);
    CHECK(power > 0);
    CHECK(power <= 1);
    CHECK(rgb[0] == Approx(a.r));
    CHECK(rgb[1] == Approx(a.g));
    CHECK(rgb[2] == Approx(a.b));
    if (std::string(a.key) != "CuSO4")
      CHECK(snap().ph == Approx(7));
  }
}
CASE("composition and career metadata") {
  char buf[16384];
  ml("water", 20);
  g("Na", .1);
  CHECK(chemsim_vessel_get_composition_json_utf8(s, 1, buf, 2) != 0);
  REQUIRE(chemsim_vessel_get_composition_json_utf8(s, 1, buf, sizeof buf) == 0);
  auto j = nlohmann::json::parse(buf);
  CHECK(j.at("ph").get<double>() == Approx(snap().ph));
  CHECK(j.at("temperature_c").get<double>() == Approx(snap().temperature_c));
  CHECK(j.at("volume_litres").get<double>() == Approx(.02));
  CHECK(j.at("last_equation").get<std::string>() == eq());
  bool found = false;
  for (auto &row : j.at("species"))
    if (row.at("id") == "H2") {
      found = true;
      CHECK(row.at("moles").get<double>() == Approx(n("H2")));
    }
  CHECK(found);
  CHECK(chemsim_contract_list_json_utf8(s, buf, 2) != 0);
  REQUIRE(chemsim_contract_list_json_utf8(s, buf, sizeof buf) == 0);
  auto list = nlohmann::json::parse(buf);
  CHECK(list.size() == 30);
  for (auto &c : list) {
    CHECK_FALSE(c.contains("answers"));
    CHECK_FALSE(c.contains("setup_ml"));
  }
}
CASE("forensic answers are tied to the prepared sample") {
  char buf[256];
  double score = -1;
  for (auto [key, answer] : {std::pair{"unknown-acid", " Acid "},
                             {"unknown-silver", "Ag+"},
                             {"unknown-iron", "Fe3+"}}) {
    REQUIRE(chemsim_contract_setup_vessel(s, 1, key) == 0);
    CHECK(chemsim_contract_setup_vessel(s, 1, "missing") != 0);
    CHECK(chemsim_contract_evaluate(s, 1, key, "wrong", &score, buf,
                                    sizeof buf) == 0);
    CHECK(score == 0);
    CHECK(chemsim_contract_evaluate(s, 1, key, answer, &score, buf, 1) != 0);
    CHECK(chemsim_contract_evaluate(s, 1, key, answer, &score, buf,
                                    sizeof buf) == 0);
    CHECK(score == 100);
    reset();
    CHECK(chemsim_contract_evaluate(s, 1, key, answer, &score, buf,
                                    sizeof buf) != 0);
  }
}
CASE("synthesis yield purity and pH") {
  for (auto [key, stock, amount] : {std::tuple{"golden-rain", "KI", 20.},
                                    {"schweizer", "NH3-1M", 40.},
                                    {"neutral-salt", "NaOH", 10.}}) {
    REQUIRE(chemsim_contract_setup_vessel(s, 1, key) == 0);
    auto evaluate = [&]() {
      char buf[256];
      double score = -1;
      REQUIRE(chemsim_contract_evaluate(s, 1, key, nullptr, &score, buf,
                                        sizeof buf) == 0);
      return score;
    };
    CHECK(evaluate() == 0);
    ml(stock, amount / 2);
    CHECK(evaluate() < 60);
    ml(stock, amount / 2);
    CHECK(evaluate() == 100);
    ml("LiCl", 20);
    CHECK(evaluate() < 50);
  }
}

CASE("journal preserves intermediate equations and resets per vessel") {
  char buf[256]{};
  auto at = [&](int i) { return chemsim_vessel_discovery_utf8(s, 1, i, buf, sizeof buf); };
  CHECK(at(0) == 1);
  CHECK(at(-1) == -1);
  ml("water", 50);
  g("CaO", 1);
  tick();
  REQUIRE(at(0) == 0);
  CHECK(std::string(buf).find("CaO +") == 0);
  CHECK(chemsim_vessel_discovery_utf8(s, 1, 0, buf, 2) == -1);
  REQUIRE(at(1) == 0);
  CHECK(std::string(buf) == eq());
  g("CaO", 1);
  tick();
  CHECK(at(2) == 1);
  reset();
  CHECK(at(0) == 1);
}

CASE("career solid dose can finish without bypassing purity") {
  for (double grams : {3., 3.35, 4.}) {
    REQUIRE(chemsim_contract_setup_vessel(s, 1, "golden-rain") == 0);
    g("potassium-iodide", grams);
    double score = 0, purity = 0;
    char feedback[256]{};
    REQUIRE(chemsim_contract_evaluate_details(s, 1, "golden-rain", nullptr,
              &score, feedback, sizeof feedback, &purity) == 0);
    CHECK((score == 100) == (grams == 3.35));
    if (grams == 4.) CHECK(purity < .95);
  }
}

CASE("water mist and boiling are optical cues, not a gas hazard or mass change") {
  heat(1000);
  CHECK(snap().temperature_c > 100);
  CHECK(snap().gas_plume_opacity == 0);
  CHECK(snap().bubble_rate_hz == 0);
  reset();
  ml("water", 100);
  const double capacity = s->vessels.at(1).capacity;
  const double water = n("H2O");
  CHECK(snap().gas_plume_opacity == 0);
  heat((96 - snap().temperature_c) * capacity);
  auto warm = snap();
  CHECK(warm.gas_plume_opacity > 0);
  CHECK(warm.bubble_rate_hz == 0);
  heat(4 * capacity);
  const auto boiling = snap();
  CHECK(boiling.gas_plume_opacity > warm.gas_plume_opacity);
  CHECK(boiling.gas_plume_rgb[0] > .8f);
  CHECK(boiling.bubble_rate_hz > 0);
  CHECK(boiling.hazard_flags == CHEM_HOT);
  CHECK(n("H2O") == water);
  CHECK(s->vessels.at(1).gas == 0);
  std::unique_ptr<ChemLabSim,decltype(&chemsim_destroy)> still(chemsim_clone(s),chemsim_destroy);
  REQUIRE(still);
  REQUIRE(chemsim_vessel_tick(still.get(),1,2,25,0));
  ChemVesselVisualSnapshot no_hood{};
  REQUIRE(chemsim_vessel_get_visual_snapshot(still.get(),1,&no_hood));
  tick(2,1);
  CHECK(snap().temperature_c == Approx(no_hood.temperature_c));
  CHECK(snap().gas_plume_opacity < .001);
  CHECK(no_hood.gas_plume_opacity > .01);
  heat(2 * capacity);
  CHECK(snap().gas_plume_opacity > .1);
  heat(-10 * capacity);
  CHECK(snap().gas_plume_opacity == 0);
  CHECK(snap().bubble_rate_hz == 0);
}

CASE("alkali flashes are per reaction and independent from cumulative milestones") {
  CHECK(chemsim_vessel_take_flashes(nullptr, 1) == 0);
  CHECK(chemsim_vessel_take_flashes(s, -1) == 0);
  for (auto bit : {CHEM_SODIUM_WATER, CHEM_POTASSIUM_WATER}) {
    reset();
    const char *metal = bit == CHEM_SODIUM_WATER ? "sodium" : "potassium";
    g(metal, .01);
    CHECK(chemsim_vessel_take_flashes(s, 1) == 0);
    ml("water", 50);
    for (int repeat = 0; repeat < 3; ++repeat) {
      if (repeat) g(metal, .01);
      tick();
      CHECK(chemsim_vessel_take_flashes(s, 1) == bit);
      CHECK(chemsim_vessel_take_flashes(s, 1) == 0);
      tick();
      CHECK(chemsim_vessel_take_flashes(s, 1) == 0);
      CHECK((chemsim_vessel_milestones(s, 1) & bit) != 0);
    }
    g(metal, .01);
    tick();
    reset();
    CHECK(chemsim_vessel_take_flashes(s, 1) == 0);
  }
}

CASE("precise neutralization requires an actual reaction and a neutral endpoint") {
  ml("water", 20);
  CHECK(chemsim_vessel_milestones(s, 1) == 0);
  ml("HCl-1M", 10);
  ml("NaOH", 9);
  CHECK(chemsim_vessel_milestones(s, 1) == 0);
  ml("NaOH", 1);
  CHECK(chemsim_vessel_milestones(s, 1) == CHEM_PRECISE_NEUTRALIZATION);
  reset();
  CHECK(chemsim_vessel_milestones(s, 1) == 0);
  CHECK(chemsim_vessel_milestones(nullptr, 1) == 0);
}

CASE("visible spectra agree with the original RGB ABI, including mixtures") {
  uint32_t seen = 0, bit = 1;
  float rgb[3], intensity, original[3], strength;
  auto read = [&]() {
    REQUIRE(!chemsim_vessel_flame_test(s, 1, rgb, &intensity, &bit));
    REQUIRE(!chemsim_vessel_get_flame_rgb(s, 1, original, &strength));
    CHECK(intensity == strength);
    for (int i = 0; i < 3; ++i) CHECK(original[i] == rgb[i]);
  };
  read();
  CHECK(bit == 0);
  for (auto key : {"sodium-hydroxide", "potassium-iodide", "copper-sulfate",
                   "strontium-chloride", "barium-chloride", "lithium-chloride", "calcium-chloride"}) {
    reset();
    ml("water", 10);
    g(key, .25);
    read();
    CHECK(bit != 0);
    CHECK((seen & bit) == 0);
    seen |= bit;
  }
  CHECK(seen == CHEM_FLAME_ALL);
  ml("NaCl", 10);
  read();
  CHECK(bit == CHEM_FLAME_NA);
  reset();
  g("LiCl", 1);
  read();
  CHECK(bit == 0);
  CHECK(chemsim_vessel_flame_test(nullptr, 1, rgb, &intensity, &bit));
  CHECK(bit == 0);
}

CASE("Career targets are reachable with the actual bench stocks and discrete drops") {
  char feedback[256]{};
  double score, purity;
  auto submit = [&](const char *id, const char *guess = nullptr) {
    REQUIRE(!chemsim_contract_evaluate_details(s, 1, id, guess, &score,
                                              feedback, sizeof feedback, &purity));
    CHECK(score == 100);
  };
  for (auto [id, guess] : {std::pair{"unknown-acid", "Axit"},
                         {"unknown-silver", "Ag⁺"}, {"unknown-iron", "Fe³⁺"}}) {
    REQUIRE(!chemsim_contract_setup_vessel(s, 1, id));
    submit(id, guess);
  }
  REQUIRE(!chemsim_contract_setup_vessel(s, 1, "neutral-salt"));
  for (int i = 0; i < 200; ++i) {
    ml("sodium-hydroxide", .05);
    tick(.25);
  }
  submit("neutral-salt");
  REQUIRE(!chemsim_contract_setup_vessel(s, 1, "schweizer"));
  ml("ammonia", 3.04);
  tick(.05);
  submit("schweizer");
  REQUIRE(!chemsim_contract_setup_vessel(s, 1, "golden-rain"));
  g("potassium-iodide", 3.35);
  tick(.05);
  submit("golden-rain");
}

CASE("composition exposes formula labels while preserving stable species ids") {
  auto labels = [&] {
    char buf[16384];
    REQUIRE(!chemsim_vessel_get_composition_json_utf8(s, 1, buf, sizeof buf));
    std::map<std::string, std::string> list;
    auto json = nlohmann::json::parse(buf);
    for (auto &row : json.at("species"))
      list[row.at("id").get<std::string>()] = row.at("formula").get<std::string>();
    return list;
  };
  g("calcium-chloride", .2);
  CHECK(labels().at("calcium-chloride") == "CaCl2(s)");
  ml("water", 20);
  CHECK(labels().at("Ca") == "Ca2+");
  CHECK(labels().at("Cl") == "Cl-");
  g("sodium-carbonate", .2);
  CHECK(eq() == "Ca2+ + CO3(2-) -> CaCO3(s)");
  reset();
  ml("CuSO4", 1);
  ml("NaOH", 1);
  CHECK(labels().at("blue") == "Cu(OH)2(s)");
  CHECK(labels().at("Cu") == "Cu2+");
  reset();
  ml("NH4Cl", 10);
  CHECK(labels().at("boundN").empty());
  CHECK(labels().at("N") == "NH3 / NH4+");
}

CASE("hazard bits distinguish corrosion from overheating and clear on reset") {
  CHECK(snap().hazard_flags == 0);
  ml("HCl-1M", 10);
  CHECK((snap().hazard_flags & CHEM_CORROSIVE) != 0);
  CHECK((snap().hazard_flags & CHEM_HOT) == 0);
  ml("NaOH", 10);
  CHECK((snap().hazard_flags & CHEM_CORROSIVE) == 0);
  heat(4500);
  CHECK((snap().hazard_flags & CHEM_HOT) != 0);
  reset();
  CHECK(snap().hazard_flags == 0);
}

CASE("tube capacity rejects overflow atomically and survives replacement") {
  REQUIRE(chemsim_vessel_configure(s, 1, 20, 0));
  ml("water", 19.95);
  ml("water", .05);
  const double water = n("H2O");
  CHECK_FALSE(chemsim_vessel_dose_volume_ml(s, 1, "water", .05));
  CHECK_FALSE(chemsim_vessel_configure(s, 1, 10, 0));
  CHECK(n("H2O") == water);
  CHECK(snap().liquid_volume_litres == Approx(.020));
  REQUIRE(chemsim_vessel_configure(s, 1, 1, 0) == 0);
  reset();
  REQUIRE(chemsim_vessel_configure(s, 1, 1, 0));
  ml("water", 1);
  CHECK(chemsim_contract_setup_vessel(s, 1, "unknown-acid") != 0);
  CHECK(snap().liquid_volume_litres == Approx(.001));
  reset();
  CHECK_FALSE(chemsim_vessel_dose_volume_ml(s, 1, "water", 1.05));
  REQUIRE(chemsim_vessel_configure(s, 1, 250, 0));
  REQUIRE(chemsim_contract_setup_vessel(s, 1, "unknown-acid") == 0);
  CHECK_FALSE(chemsim_vessel_dose_volume_ml(s, 1, "water", 250));
}

CASE("hotplate holds its setpoint and leaves an empty vessel at ambient") {
  auto run = [&](double seconds, double target, double watts) {
    return chemsim_vessel_tick_controlled(s, 1, seconds, 25, 0, target, watts, 0);
  };
  REQUIRE(run(10, 60, 300));
  CHECK(snap().temperature_c == 25);
  ml("water", 50);
  REQUIRE(run(1, 60, 300));
  CHECK(snap().temperature_c > 25);
  CHECK(snap().temperature_c < 28);
  REQUIRE(run(60, 60, 300));
  CHECK(snap().temperature_c == Approx(60));
  REQUIRE(run(2, 60, 300));
  CHECK(snap().temperature_c == Approx(60));
  REQUIRE(run(2, 35, 300));
  CHECK(snap().temperature_c > 35);
  REQUIRE(run(5, 60, 0));
  CHECK(snap().temperature_c < 60);
  CHECK_FALSE(chemsim_vessel_tick_controlled(s, 1, 1, 25, 0, 60, 300, 1.1));
}

CASE("stirring speeds gradual glucose dissolution without changing sample mass") {
  REQUIRE(chemsim_vessel_configure(s, 1, 250, 1));
  auto measure = [&](double stir) {
    reset();
    g("glucose", 1);
    REQUIRE(chemsim_vessel_tick_controlled(s, 1, 1, 25, 0, 25, 0, stir));
    CHECK(n("glucose") == 0);
    ml("water", 40);
    CHECK(n("glucose") == 0);
    REQUIRE(chemsim_vessel_tick_controlled(s, 1, 1, 25, 0, 25, 0, stir));
    const double dry = s->vessels.at(1).dry.at("glucose");
    CHECK((n("glucose") + dry) * s->catalog.at("glucose").mass == Approx(1));
    return n("glucose");
  };
  const double still = measure(0), stirred = measure(1);
  CHECK(still > 0);
  CHECK(stirred > still);
  reset();
  ml("water", 40);
  g("glucose", 1);
  CHECK(n("glucose") == 0);
  REQUIRE(chemsim_vessel_configure(s, 1, 250, 0));
  tick();
  CHECK(n("glucose") * s->catalog.at("glucose").mass == Approx(1));
}

CASE("Dilution contracts check exact amount, final volume and overdilution") {
  for (const auto& [name, volume] : {std::pair{"glucose-dilution",45.0},
                                      std::pair{"salt-standard",84.6}}) {
    REQUIRE(!chemsim_contract_setup_vessel(s,1,name));
    double score=0;
    char text[256];
    auto evaluate = [&] {
      REQUIRE(!chemsim_contract_evaluate(s,1,name,nullptr,&score,text,sizeof text));
      return score;
    };
    CHECK(evaluate()<100);
    ml("water",volume);
    CHECK(evaluate()==100);
    ml("water",2);
    CHECK(evaluate()<100);
  }
}

CASE("Contract assay follows concentration and distinguishes blanks from contamination") {
  double gNow=-1, goal, molar, target, impurities;
  auto read = [&] { return chemsim_contract_assay(s,1,"glucose-standard",&gNow,&goal,&molar,&target,&impurities); };
  CHECK(read()!=0);
  CHECK(gNow==-1);
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"glucose-standard"));
  REQUIRE(!read());
  CHECK(gNow==0);
  CHECK(impurities==0);
  CHECK(goal==Approx(.90078));
  CHECK(target==Approx(.05));
  g("glucose",.901);
  REQUIRE(!read());
  CHECK(gNow==Approx(.901));
  CHECK(molar==Approx(.901/18.0156));
  ml("water",10);
  g("KI",.1);
  REQUIRE(!read());
  CHECK(molar<target);
  CHECK(impurities>0);
  CHECK(gNow==Approx(.901));
}

CASE("Glucose standard checks concentration, excess, dilution and dissolved impurities") {
  const char *key = "glucose-standard";
  char buf[16384];
  double score, purity;
  auto evaluate = [&]() {
    REQUIRE(!chemsim_contract_evaluate_details(s,1,key,nullptr,&score,buf,sizeof buf,&purity));
    return score;
  };
  REQUIRE(!chemsim_contract_setup_vessel(s,1,key));
  CHECK(evaluate()==0);
  g("glucose",.901);
  CHECK(evaluate()==100);
  REQUIRE(!chemsim_vessel_get_composition_json_utf8(s,1,buf,sizeof buf));
  for (auto item : nlohmann::json::parse(buf).at("species").get<std::vector<nlohmann::json>>())
    if (item.at("id")=="glucose") {
      CHECK(item.at("grams").get<double>()==Approx(.901));
      CHECK(item.at("molar").get<double>()==Approx(.901/18.0156));
    }
  ml("water",10);
  CHECK(evaluate()<100);
  g("glucose",.09);
  CHECK(evaluate()<100);
  REQUIRE(!chemsim_contract_setup_vessel(s,1,key));
  g("glucose",.901);
  g("KI",.1);
  CHECK(evaluate()<100);
  CHECK(purity<.995);
}

CASE("Filtration conserves ions, leaves precipitate and rejects overflow atomically") {
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"golden-rain"));
  ml("KI",20);
  double solid=n("PbI2"), potassium=n("K"), litres=snap().liquid_volume_litres;
  REQUIRE(solid>0);
  REQUIRE(chemsim_vessel_reset(s,2,25));
  REQUIRE(chemsim_vessel_configure(s,2,20,0));
  CHECK_FALSE(chemsim_filter_ml(s,1,s,2,21));
  CHECK_FALSE(chemsim_filter_ml(s,1,s,2,-1));
  CHECK_FALSE(chemsim_filter_ml(s,1,s,2,NAN));
  CHECK(snap().liquid_volume_litres==litres);
  REQUIRE(chemsim_filter_ml(s,1,s,2,10));
  CHECK(snap().liquid_volume_litres==Approx(litres-.01));
  CHECK(n("PbI2")==solid);
  CHECK(n("K")+s->vessels.at(2).get("K")==Approx(potassium));
  CHECK(s->vessels.at(2).get("PbI2")<1e-10);
}

CASE("Watch glass: recover mineral cake, transfer the contract and conserve the filtrate") {
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"chalk-filter"));
  REQUIRE(chemsim_vessel_reset(s,2,25));
  REQUIRE(chemsim_vessel_reset(s,3,25));
  double score, purity, mass=-1, made, goal, molar, target, impurity;
  char text[256];
  auto assess = [&](int id) {
    REQUIRE(!chemsim_contract_evaluate_details(s,id,"chalk-filter",nullptr,&score,text,sizeof text,&purity));
    REQUIRE(!chemsim_contract_assay(s,id,"chalk-filter",&made,&goal,&molar,&target,&impurity));
  };
  assess(1);
  const double solid = n("calcite"), sodium=n("Na");
  CHECK(solid > .0049);
  CHECK(impurity>19);
  CHECK(score<100);
  REQUIRE(chemsim_vessel_configure(s,2,20,0));
  CHECK_FALSE(chemsim_filter_recover(s,1,s,2,s,3,&mass));
  CHECK(mass==-1);
  CHECK(snap().liquid_volume_litres==Approx(.05));
  CHECK(n("calcite")==solid);
  REQUIRE(chemsim_vessel_configure(s,2,100,0));
  CHECK_FALSE(chemsim_filter_recover(s,1,s,2,s,2,&mass));
  CHECK_FALSE(chemsim_filter_recover(s,1,s,2,s,3,nullptr));
  REQUIRE(chemsim_filter_recover(s,1,s,2,s,3,&mass));
  CHECK(snap().liquid_volume_litres==0);
  CHECK(n("calcite")==0);
  CHECK(s->vessels.at(2).aqueous==Approx(.05));
  CHECK(s->vessels.at(2).get("Na")==Approx(sodium));
  CHECK(s->vessels.at(3).get("calcite")==Approx(solid));
  CHECK(mass==Approx(solid*100.087));
  assess(3);
  CHECK(mass==Approx(made));
  CHECK(impurity==0);
  CHECK(molar<0);
  CHECK(score==100);
  CHECK(purity==1);
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"chalk-filter"));
  CHECK_FALSE(chemsim_filter_recover(s,1,s,2,s,3,&mass));
  REQUIRE(chemsim_vessel_reset(s,2,25));
  CHECK_FALSE(chemsim_filter_recover(s,1,s,2,s,3,&mass));
  REQUIRE(chemsim_filter_ml(s,1,s,2,50));
  assess(1);
  CHECK(score<100);
}

CASE("Watch glass rejects clear liquid, unmapped solids, and samples with indicator") {
  REQUIRE(chemsim_vessel_reset(s,2,25));
  REQUIRE(chemsim_vessel_reset(s,3,25));
  double mass=-1;
  ml("water",50);
  CHECK_FALSE(chemsim_filter_recover(s,1,s,2,s,3,&mass));
  g("calcium-carbonate",.4);
  REQUIRE(chemsim_vessel_set_indicator(s,1,1));
  CHECK_FALSE(chemsim_filter_recover(s,1,s,2,s,3,&mass));
  REQUIRE(chemsim_vessel_set_indicator(s,1,0));
  g("copper",.05);
  CHECK_FALSE(chemsim_filter_recover(s,1,s,2,s,3,&mass));
  CHECK(mass==-1);
  CHECK(snap().liquid_volume_litres==Approx(.05));
}

CASE("Saline instrument tracks recovered water, mass and concentration in different instances") {
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"brine-recovery"));
  auto *receiver = chemsim_create("data");
  REQUIRE(receiver);
  REQUIRE(chemsim_vessel_reset(receiver,0,25));
  REQUIRE(chemsim_vessel_configure(receiver,0,50,0));
  const double water=n("H2O"), sodium=n("Na"), heat=s->vessels.at(1).capacity;
  double total=-1,score=0,mass,goal,molar,target,impurity;
  char buf[256];
  auto checkScore = [&]{
    REQUIRE(!chemsim_contract_assay(s,1,"brine-recovery",&mass,&goal,&molar,&target,&impurity));
    REQUIRE(!chemsim_contract_evaluate(s,1,"brine-recovery",nullptr,&score,buf,sizeof buf));
    return score;
  };
  CHECK(checkScore()==0);
  CHECK(molar==Approx(.05));
  CHECK_FALSE(chemsim_distill_water_ml(s,1,receiver,0,NAN,&total));
  CHECK_FALSE(chemsim_distill_water_ml(s,1,receiver,0,51,&total));
  CHECK_FALSE(chemsim_distill_water_ml(s,1,s,1,5,&total));
  CHECK(total==-1);
  REQUIRE(chemsim_distill_water_ml(s,1,receiver,0,20,&total));
  CHECK(total==20);
  CHECK(checkScore()>0);
  CHECK(score<100);
  for (int step=0; step<30; ++step) REQUIRE(chemsim_distill_water_ml(s,1,receiver,0,1,&total));
  CHECK(total==50);
  CHECK(checkScore()==100);
  CHECK(molar==Approx(.1));
  CHECK(mass==Approx(.2922));
  CHECK(impurity==0);
  const auto &condensate=receiver->vessels.at(0);
  CHECK(condensate.get("Na")==0);
  CHECK(condensate.get("Cl")==0);
  CHECK(condensate.aqueous==Approx(.05));
  CHECK(condensate.get("H2O")+n("H2O")==Approx(water));
  CHECK(n("Na")==sodium);
  CHECK(s->vessels.at(1).capacity+condensate.capacity==Approx(heat+12));
  CHECK_FALSE(chemsim_distill_water_ml(s,1,receiver,0,.01,&total));
  CHECK(total==50);
  REQUIRE(chemsim_vessel_reset(receiver,0,25));
  REQUIRE(chemsim_distill_water_ml(s,1,receiver,0,1,&total));
  CHECK(checkScore()<100);
  CHECK_FALSE(chemsim_distill_water_ml(s,1,receiver,0,45,&total));
  g("glucose",.1);
  CHECK_FALSE(chemsim_distill_water_ml(s,1,receiver,0,1,&total));
  CHECK(total==51);
  chemsim_destroy(receiver);
}

CASE("Condenser cannot claim recovery by pouring or cross contamination") {
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"brine-recovery"));
  REQUIRE(chemsim_vessel_reset(s,2,25));
  REQUIRE(chemsim_vessel_dose_volume_ml(s,2,"glucose-1M",1));
  double volume=0;
  CHECK_FALSE(chemsim_distill_water_ml(s,1,s,2,1,&volume));
  REQUIRE(chemsim_vessel_reset(s,2,25));
  REQUIRE(chemsim_filter_ml(s,1,s,2,50));
  double score;
  char buf[256];
  REQUIRE(!chemsim_contract_evaluate(s,1,"brine-recovery",nullptr,&score,buf,sizeof buf));
  CHECK(score==0);
  CHECK(volume==0);
}

CASE("Mortar changes dissolution speed only for the prepared fraction") {
  REQUIRE(chemsim_vessel_configure(s,1,250,1));
  auto one_second = [&](double coarse,double fine) {
    reset();
    ml("water",100);
    if (coarse) g("glucose",coarse);
    if (fine) REQUIRE(chemsim_vessel_add_milled_sample(s,1,"glucose",fine));
    REQUIRE(chemsim_vessel_tick(s,1,1,25,0));
    double dry=s->vessels.at(1).dry.at("glucose");
    CHECK((dry+n("glucose"))*180.156==Approx(coarse+fine));
    return n("glucose");
  };
  const double slow=one_second(1,0), quick=one_second(0,1);
  CHECK(quick>slow);
  CHECK(one_second(.5,.5)==Approx(.5*(slow+quick)));
  CHECK_FALSE(chemsim_vessel_add_milled_sample(s,1,"KI",.2));
  CHECK_FALSE(chemsim_vessel_add_milled_sample(s,1,nullptr,.2));
  CHECK_FALSE(chemsim_vessel_add_milled_sample(s,1,"glucose",NAN));
  reset();
  CHECK(s->vessels.at(1).fine_dry_mol==0);
  CHECK(s->vessels.at(1).milled_total_mol==0);
}

CASE("Mortar standard needs both preparation and the specified concentration") {
  double score=0;
  char text[256];
  auto result = [&]{
    REQUIRE(!chemsim_contract_evaluate(s,1,"fine-glucose",nullptr,&score,text,sizeof text));
    return score;
  };
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"fine-glucose"));
  g("glucose",1.8);
  CHECK(result()<100);
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"fine-glucose"));
  REQUIRE(chemsim_vessel_configure(s,1,250,1));
  REQUIRE(chemsim_vessel_add_milled_sample(s,1,"glucose",1.8));
  CHECK(result()==0);
  REQUIRE(chemsim_vessel_tick(s,1,25,25,0));
  CHECK(result()==100);
  ml("water",5);
  CHECK(result()<100);
}

CASE("grading exposes criteria but no unknown composition and never changes the sample") {
  ChemContractGrade grade{};
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"unknown-acid"));
  REQUIRE(!chemsim_contract_grade(s,1,"unknown-acid","wrong",1,&grade));
  CHECK(grade.applicable == CHEM_IDENTIFICATION);
  CHECK(grade.passed == 0);
  CHECK(grade.safety_points == 0);
  CHECK(grade.delta_ph == 0);
  REQUIRE(!chemsim_contract_grade(s,1,"unknown-acid","acid",0,&grade));
  CHECK(grade.score == 100);
  CHECK(grade.passed == grade.applicable);
  CHECK(chemsim_contract_grade(s,1,"unknown-silver","",0,&grade) != 0);
  CHECK(grade.score == 100);
  CHECK(chemsim_contract_grade(s,1,"unknown-acid","",0,nullptr) != 0);
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"glucose-standard"));
  REQUIRE(!chemsim_contract_grade(s,1,"glucose-standard",nullptr,0,&grade));
  CHECK(grade.delta_molar == Approx(-.05));
  CHECK((grade.passed & CHEM_AMOUNT) == 0);
  CHECK((grade.passed & CHEM_MOLARITY) == 0);
  g("glucose",.901);
  REQUIRE(!chemsim_contract_grade(s,1,"glucose-standard",nullptr,1,&grade));
  CHECK(grade.score == 100);
  CHECK(grade.passed == grade.applicable);
  CHECK(grade.safety_points == 0);
}

CASE("journal groups and reference colour are independent of UI locale") {
  CHECK(chemsim_equation_groups("Pb2+ + 2I- -> PbI2(s)") == CHEM_PRECIPITATION);
  CHECK(chemsim_equation_groups("H+ + OH- -> H2O") == CHEM_ACID_BASE);
  CHECK(chemsim_equation_groups("2Na + 2H2O -> 2Na+ + 2OH- + H2") == (CHEM_REDOX | CHEM_GAS_FORMATION));
  CHECK(chemsim_equation_groups("Zn + Cu2+ -> Zn2+ + Cu") == CHEM_REDOX);
  CHECK(chemsim_equation_groups("NH3(aq) -> NH3(g)") == CHEM_GAS_FORMATION);
  CHECK(chemsim_equation_groups("unknown") == CHEM_OTHER);
  float rgb[3]{};
  auto visual=snap();
  CHECK(chemsim_liquid_rgb(&visual,rgb) != 0);
  ml("CuSO4",10);
  visual=snap();
  CHECK(chemsim_liquid_rgb(&visual,rgb) == 0);
  CHECK(rgb[2]>rgb[0]);
}

#include "phase4a.inl"

CASE("boiling spends only latent heat above 100 C and preserves nonvolatile solute") {
  ml("water",100);
  g("NaCl",.5844);
  const double c=s->vessels.at(1).capacity, water=n("H2O"), salt=n("Na");
  heat(75*c);
  CHECK(n("H2O")==water);
  for (int step=1;step<=10;++step) {
    heat(225.7);
    const auto a=snap();
    CHECK(a.temperature_c==Approx(100));
    CHECK(a.liquid_volume_litres==Approx(.100-.0001*step));
    CHECK((water-n("H2O"))*18.015==Approx(.1*step));
    CHECK(s->vessels.at(1).capacity==Approx(c-.418*step));
    CHECK(n("Na")==salt);
    CHECK(n("Cl")==salt);
    CHECK(a.hazard_flags==CHEM_HOT);
    CHECK(a.gas_plume_opacity>0);
    CHECK(a.bubble_rate_hz>0);
  }
  REQUIRE(chemsim_vessel_set_sealed(s,1,1)==0);
  const double sealed=n("H2O");
  heat(5000);
  CHECK(n("H2O")==sealed);
  CHECK(snap().temperature_c==100);
  REQUIRE(chemsim_vessel_set_sealed(s,1,0)==0);
  heat(1e6);
  CHECK(n("H2O")==0);
  CHECK(n("Na")==salt);
  CHECK(snap().liquid_volume_litres==0);
  CHECK(snap().gas_plume_opacity==0);
  CHECK(snap().bubble_rate_hz==0);
  heat(100);
  CHECK(snap().temperature_c>100);
}
CASE("continuous heating plateaus, fresh heat sustains steam and cooling stops it") {
  ml("water",50);
  REQUIRE(chemsim_vessel_tick_controlled(s,1,30,25,0,240,1000,0));
  CHECK(snap().temperature_c==100);
  CHECK(snap().liquid_volume_litres<.05);
  const double initial=n("H2O");
  for (int i=0;i<120;++i) {
    REQUIRE(chemsim_vessel_apply_heat_watts(s,1,750,1./60));
    CHECK(snap().temperature_c<=100);
    tick(1./60,1);
  }
  CHECK(n("H2O")<initial);
  CHECK(snap().bubble_rate_hz>0);
  tick(30,1);
  CHECK(snap().gas_plume_opacity==0);
  CHECK(snap().bubble_rate_hz==0);
  reset(); ml("CuSO4",10); ml("NaOH",20); heat(16000);
  CHECK(n("CuO")==Approx(.01));
  CHECK(snap().temperature_c==100);
  CHECK(snap().liquid_volume_litres<.03);
}
CASE("career catalog keeps source order inside each chapter and unlock threshold") {
  char buf[16384];
  REQUIRE(!chemsim_contract_list_json_utf8(s,buf,sizeof buf));
  auto rows=nlohmann::json::parse(buf);
  nlohmann::json source;
  std::ifstream("data/contracts.json")>>source;
  REQUIRE(rows.size()==source.size());
  CHECK(rows.front()["id"]=="unknown-acid");
  CHECK(rows.back()["id"]=="case-06");
  std::tuple<int,int,size_t> prior{0,0,0};
  for (const auto& row:rows) {
    const auto &c=s->contracts.at(row["id"].get<std::string>());
    CHECK(source.at(c.order)["id"]==row["id"]);
    const auto key=std::make_tuple(c.chapter,c.unlock,c.order);
    CHECK(key>prior);
    prior=key;
  }
}
CASE("localized single answers fold the supported alphabets and still enforce evidence") {
  auto check=[&](const char *id,const char *answer,int expected=100) {
    CAPTURE(answer);
    ChemContractGrade grade{};
    REQUIRE(!chemsim_contract_grade(s,1,id,answer,0,&grade));
    CHECK(grade.score==expected);
  };
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"unknown-acid"));
  for (auto a:{" SÄURE ","ÁCIDO","КИСЛОТА","ASİT","KWAS","ＨＣｌ"}) check("unknown-acid",a);
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"unknown-silver"));
  for (auto a:{"BẠC","Ag⁺"," Ag ^ + ","GÜMÜŞ","СЕРЕБРО"}) check("unknown-silver",a);
  check("unknown-silver","Ag⁻",0);
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"unknown-iron"));
  for (auto a:{"IRON (III)","SẮT(III)","三价铁离子","鉄（Ⅲ）イオン","철(III) 이온","EISEN(III)",
               "FER(III)","HIERRO(III)","FERRO(III)","ЖЕЛЕЗО(III)","ŻELAZO(III)","DEMİR(III)",
               "Fe³⁺","Fe^3+","Fe₃⁺","Fe ³⁺"}) check("unknown-iron",a);
  for (auto a:{"Fe²⁺","Fe","Fe³⁻","Fe3+,Ag+"," ","^"}) check("unknown-iron",a,0);
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"organic-unknown"));
  check("organic-unknown","salicylic acid",0);
  ml("FeCl3",1);
  for (auto a:{"salicylic acid","AXIT SALICYLIC","水杨酸","サリチル酸","살리실산","SALICYLSÄURE",
               "acide salicylique","ÁCIDO SALICÍLICO","САЛИЦИЛОВАЯ КИСЛОТА","kwas salicylowy",
               "SALİSİLİK ASİT","C₇H6O₃","C7H6O3"}) check("organic-unknown",a);
  check("organic-unknown","acetylsalicylic acid",0);
}
CASE("journal handles reversible ionic reactions without gas substring matches") {
  CHECK(chemsim_equation_groups("ClO- + Cl- + 2H+ -> Cl2 + H2O")== (CHEM_REDOX|CHEM_GAS_FORMATION));
  CHECK(chemsim_equation_groups("H+ + OH- <=> H2O")==CHEM_ACID_BASE);
  CHECK(chemsim_equation_groups("3Ag+ + PO4(3-) ⇌ Ag3PO4(s)")==CHEM_PRECIPITATION);
  CHECK(chemsim_equation_groups("NH3(aq) <=> NH3(g)")==CHEM_GAS_FORMATION);
  CHECK(chemsim_equation_groups("Fe3+ + SCN- <=> [Fe(SCN)]2+")==CHEM_OTHER);
  CHECK(chemsim_equation_groups("X -> CaCl2 + NO2- + H2O2")==CHEM_OTHER);
}
CASE("fructose shares the alkaline reducing-sugar mirror budget but sucrose does not") {
  ml("AgNO3",10);
  g("fructose",1.80156);
  CHECK(n("mirror")==0);
  ml("ammonia",5);
  CHECK(n("mirror")==Approx(.01));
  CHECK(n("fructose")==Approx(.005));
  CHECK(n("gluconate")==Approx(.005));
  CHECK(snap().silver_mirror_coverage>.9);
  CHECK((chemsim_vessel_milestones(s,1)&CHEM_SILVER_MIRROR)!=0);
  reset(); ml("AgNO3",10); ml("ammonia",5); g("sucrose",.5);
  CHECK(n("mirror")==0);
  g("glucose",.180156); g("fructose",.90078);
  CHECK(n("mirror")==Approx(.01));
  CHECK(n("fructose")==Approx(.001));
}
CASE("acid-limited nitrite disproportionation has balanced nitrogen and toxic gas") {
  ml("NaNO2",10);
  CHECK(n("NO")==0);
  CHECK((snap().hazard_flags&CHEM_OXIDIZER)!=0);
  ml("HCl-1M",4);
  CHECK(n("nitrite")==Approx(.006));
  CHECK(n("NO")==Approx(.002));
  CHECK(n("NO2")==Approx(.002));
  CHECK(n("airO2Used")==Approx(.001));
  CHECK(n("NO")+n("NO2")+n("nitrite")==Approx(.01));
  CHECK(snap().gas_plume_rgb[0]>snap().gas_plume_rgb[1]);
  CHECK(chemsim_equation_groups(eq().c_str())==(CHEM_GAS_FORMATION|CHEM_REDOX));
  ChemSurfaceState state{};
  REQUIRE(chemsim_vessel_get_surface_state(s,1,&state));
  CHECK((state.flags&CHEM_TOXIC_VAPOUR)!=0);
  tick(10,1);
  CHECK(snap().gas_plume_opacity==0);
}
CASE("phosphates use the free ion, conserve stoichiometry and redissolve in acid") {
  for (bool silver:{true,false}) for (bool reverse:{false,true}) {
    reset();
    const char *stock=silver?"AgNO3":"CaCl2", *metal=silver?"Ag":"Ca", *solid=silver?"Ag3PO4":"Ca3(PO4)2";
    const int ratio=silver?1:2;
    if (reverse) ml("Na3PO4",2*ratio);
    ml(stock,6);
    if (!reverse) ml("Na3PO4",2*ratio);
    CHECK(n(solid)>.00199);
    CHECK(n(metal)+3*n(solid)==Approx(.006));
    CHECK(n("P")+ratio*n(solid)==Approx(.002*ratio));
    const auto a=snap();
    CHECK(a.precipitate_height_m>0);
    CHECK(a.precipitate_rgb[0]==1);
    CHECK((a.precipitate_rgb[2]<.1f)==silver);
    CHECK(chemsim_equation_groups(eq().c_str())==CHEM_PRECIPITATION);
    ml("HNO3-1M",30); tick();
    CHECK(n(solid)<1e-10);
    CHECK(n(metal)==Approx(.006));
    reset(); ml("H3PO4-1M",10); ml(stock,1);
    CHECK(n(solid)==0);
  }
}
CASE("concentrated sulfate dehydrates sucrose without consuming the acid") {
  for (bool first:{false,true}) {
    reset();
    if (first) g("sucrose",.3423);
    ml("sulfuric-acid",10);
    if (!first) g("sucrose",.3423);
    CHECK(n("sucrose")==0);
    CHECK(n("charcoal")==Approx(.012));
    CHECK(n("SO4")==Approx(18.4*.98/98.079));
    CHECK(n("H2O")==Approx(18.4*.02/18.015+.011));
    CHECK(snap().precipitate_rgb[0]<.1);
    CHECK(snap().temperature_c>25);
    CHECK((snap().hazard_flags&CHEM_CORROSIVE)!=0);
  }
  reset(); ml("H2SO4-1M",10); g("sucrose",.3423); tick();
  CHECK(n("charcoal")==0);
}
CASE("dispatch reveal applies only to the owner and leaves aliquots blind") {
  char buf[4096];
  CHECK(chemsim_endless_reveal(nullptr,1)!=0);
  CHECK(chemsim_endless_reveal(s,1)!=0);
  REQUIRE(!chemsim_endless_generate(s,721054,3,1,buf,sizeof buf));
  REQUIRE(chemsim_vessel_reset(s,2,25));
  REQUIRE(chemsim_filter_ml(s,1,s,2,1));
  ml("KI",10);
  CHECK(chemsim_vessel_get_composition_json_utf8(s,1,buf,sizeof buf)!=0);
  CHECK(chemsim_endless_reveal(s,2)!=0);
  REQUIRE(!chemsim_endless_reveal(s,1));
  CHECK(!chemsim_vessel_get_composition_json_utf8(s,1,buf,sizeof buf));
  CHECK(chemsim_vessel_get_composition_json_utf8(s,2,buf,sizeof buf)!=0);
  CHECK(!eq().empty());
  CHECK(chemsim_vessel_discovery_utf8(s,1,0,buf,sizeof buf)==0);
}
CASE("copper reference explicitly marks the instrument upper limit") {
  char buf[2048];
  REQUIRE(!chemsim_uvvis_reference_json_utf8(s,buf,sizeof buf));
  CHECK(std::strstr(buf,"Cu2+   >750 / 660")!=nullptr);
  CHECK(std::strstr(buf,"780")==nullptr);
}

TEST_CASE("UFS memory and file catalogs are equivalent") {
  auto read = [](const char *path) {
    std::ifstream in(path);
    return std::string(std::istreambuf_iterator<char>(in), {});
  };
  Lab disk;
  auto r = read("data/reagents.json"), k = read("data/contracts.json");
  REQUIRE_FALSE(chemsim_create_from_memory(nullptr,k.c_str()));
  REQUIRE_FALSE(chemsim_create_from_memory(r.c_str(),nullptr));
  REQUIRE_FALSE(chemsim_create_from_memory("{",k.c_str()));
  REQUIRE_FALSE(chemsim_create_from_memory(r.c_str(),"{}"));
  std::unique_ptr<ChemLabSim,decltype(&chemsim_destroy)> mem(
      chemsim_create_from_memory(r.c_str(),k.c_str()),chemsim_destroy);
  REQUIRE(mem);
  r.clear();
  k.clear();
  std::vector<char> left(65536), right(65536);
  for (auto list : {chemsim_supply_list_json_utf8, chemsim_contract_list_json_utf8}) {
    REQUIRE(list(disk.s,left.data(),left.size()) == 0);
    REQUIRE(list(mem.get(),right.data(),right.size()) == 0);
    CHECK(std::strcmp(left.data(),right.data()) == 0);
  }
  CHECK(mem->supplies == disk.s->supplies);
  auto supplies = nlohmann::json::parse(mem->supplies);
  REQUIRE(supplies.size()==102);
  auto compare = [&] {
    ChemVesselVisualSnapshot a{}, b{};
    REQUIRE(chemsim_vessel_get_visual_snapshot(disk.s,1,&a));
    REQUIRE(chemsim_vessel_get_visual_snapshot(mem.get(),1,&b));
    CHECK(std::memcmp(&a,&b,sizeof(a))==0);
    REQUIRE(chemsim_vessel_get_composition_json_utf8(disk.s,1,left.data(),left.size()) == 0);
    REQUIRE(chemsim_vessel_get_composition_json_utf8(mem.get(),1,right.data(),right.size()) == 0);
    CHECK(std::strcmp(left.data(),right.data()) == 0);
  };
  for (auto &item : supplies) {
    auto id=item.at("id").get<std::string>();
    for (auto *sim : {disk.s,mem.get()}) {
      REQUIRE(chemsim_vessel_reset(sim,1,25));
      REQUIRE(chemsim_vessel_add_reagent(sim,1,id.c_str(),1));
    }
    compare();
  }
  REQUIRE(mem->contracts.size()==30);
  CHECK(mem->contracts.size()==disk.s->contracts.size());
  for (const auto &[id,contract] : mem->contracts) {
    for (auto *sim : {disk.s,mem.get()})
      REQUIRE(chemsim_contract_setup_vessel(sim,1,id.c_str()) == 0);
    compare();
  }
}

CASE("a dry dose has a visible colour without false precipitate or suspended solids") {
  g("copper-sulfate",.4);
  const auto powder=snap();
  CHECK(powder.solid_volume_litres>0);
  CHECK(powder.precipitate_morphology==CHEM_MORPH_CRYSTALLINE);
  CHECK(powder.precipitate_rgb[2]>powder.precipitate_rgb[0]);
  CHECK(powder.precipitate_height_m==0);
  CHECK(powder.turbidity==0);
  ml("water",50);
  CHECK(snap().solid_volume_litres==0);
  CHECK(snap().precipitate_morphology==CHEM_MORPH_NONE);
  reset();
  ml("water",25);
  g("iodine",.25);
  REQUIRE(chemsim_vessel_reset(s,2,25));
  CHECK(chemsim_pipette_transfer_ml(s,1,s,2,.05)!=0);
  CHECK(snap().liquid_volume_litres==Approx(.025));
}

CASE("natural cabinet preserves inert minerals, carbonate equivalents and adsorption") {
  for (auto id: {"quartz","pyrite","native-sulfur"}) {
    reset(); ml("water",50); g(id,.2); tick();
    CHECK(snap().solid_volume_litres>0);
    CHECK(snap().bubble_rate_hz==0);
    CHECK(n("H2S")==0);
  }
  for (auto id: {"calcite","eggshell","malachite","baking-soda"}) {
    reset(); ml("vinegar",50); g(id,.1);
    CHECK(n("CO2")==Approx(.1/s->catalog.at(id).mass));
    CHECK(snap().bubble_rate_hz>0);
    if (std::string(id)=="malachite") CHECK(n("Cu")==Approx(2*n("CO2")));
  }
  reset(); ml("HCl-1M",50); g("hematite",.1); tick();
  CHECK(n("Fe3")>0);
  CHECK(n("Fe3")*.5+n("hematite")==Approx(.1/159.687));
  reset(); ml("water",50); g("halite",.1);
  CHECK(n("Na")==Approx(.1/58.44)); CHECK(n("Cl")==Approx(n("Na")));
  g("iodine",.001);
  const double iodine=n("I2");
  REQUIRE(iodine>0);
  g("activated-carbon",.5);
  CHECK(n("adsI")>0);
  CHECK(n("I2")+n("adsI")==Approx(iodine));
}

CASE("open geometry tracks a shrinking alkali bead at fixed time steps") {
  ChemSurfaceState f{};
  CHECK_FALSE(chemsim_vessel_get_surface_state(s,3,&f));
  CHECK_FALSE(chemsim_vessel_get_surface_state(nullptr,1,&f));
  CHECK_FALSE(chemsim_vessel_get_surface_state(s,1,nullptr));
  CHECK_FALSE(chemsim_vessel_set_shape(s,1,3));
  for (auto key : {"sodium","potassium"}) {
    double reference=-1;
    for (int hz : {30,60,120}) {
      reset();
      REQUIRE(chemsim_vessel_set_shape(s,1,CHEM_SHAPE_OPEN));
      ml("water",130); g(key,.1);
      const double initial=n("NaMetal")+n("KMetal");
      CHECK(initial>0);
      CHECK_FALSE(chemsim_vessel_set_shape(s,1,CHEM_SHAPE_NARROW));
      for(int i=0;i<hz/2;++i) tick(1./hz);
      REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
      CHECK(f.flags==CHEM_SURFACE_BUBBLES);
      CHECK(f.hydrogen_moles_per_second>0.);
      const double left=f.sodium_moles+f.potassium_moles;
      CHECK(left>0); CHECK(left<initial);
      CHECK(left+2*n("H2")==Approx(initial));
      if (reference>0) CHECK(left==Approx(reference));
      reference=left;
      tick(5);
      REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
      CHECK(f.sodium_moles+f.potassium_moles==0.);
      CHECK(n("H2")*2==Approx(initial));
      tick(30,1);
      REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
      CHECK(f.flags==0); CHECK(f.hydrogen_moles_per_second==0.);
    }
  }
}
CASE("narrow vessel warns before a local break and reset clears all stress") {
  ChemSurfaceState f{};
  REQUIRE(chemsim_vessel_set_shape(s,1,CHEM_SHAPE_NARROW));
  ml("water",130); g("sodium",.1); tick(.25);
  REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
  CHECK((f.flags&CHEM_NARROW_WARNING)!=0);
  CHECK_FALSE((f.flags&CHEM_HYDROGEN_BREAK)!=0);
  for(int i=0;i<60;++i) tick(1./60);
  REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
  CHECK((f.flags&CHEM_HYDROGEN_BREAK)!=0);
  reset();
  REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
  CHECK(f.flags==0);
  CHECK(s->vessels.at(1).shape==CHEM_SHAPE_NARROW);
  ml("water",50);
  heat(21000);
  REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
  CHECK(f.flags==CHEM_THERMAL_BREAK);
  reset(); ml("water",50);
  for(int i=0;i<20;++i) {heat(1000);tick(1);}
  REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
  CHECK(f.flags==0);
}
CASE("surface hazard separates dissolved toxicity from a gas release") {
  ChemSurfaceState f{};
  REQUIRE(chemsim_vessel_set_shape(s,1,CHEM_SHAPE_OPEN));
  ml("water",100); g("nickel-sulfate",.46425); tick(.05);
  CHECK((snap().hazard_flags&CHEM_TOXIC)!=0);
  REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
  CHECK(f.vapour_opacity==0); CHECK(f.flags==0);
  reset(); g("sodium-sulfide",.3902); ml("HCl-1M",15); tick(.05);
  REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
  CHECK((f.flags&CHEM_TOXIC_VAPOUR)!=0); CHECK(f.vapour_opacity>0);
  tick(30,1);
  REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
  CHECK_FALSE((f.flags&CHEM_TOXIC_VAPOUR)!=0);
}

static_assert(std::is_standard_layout_v<ChemGasTrapState> && sizeof(ChemGasTrapState) == 80);

CASE("gas collection covers each product, displacement method and splint response") {
  struct Sample {
    const char *formula, *product;
    double mass;
    std::array<float,3> rgb;
    bool absorbed;
    ChemSplintResult result;
    void (*generate)(Lab &);
  };
  const Sample samples[] = {
    {"H2","H2",2,{.85f,.92f,1},false,CHEM_SPLINT_POP,
     [](Lab &l){ l.ml("HCl-1M",4); l.g("Zn",.2); }},
    {"NH3","NH3gas",17,{.90f,.96f,.92f},true,CHEM_SPLINT_TOXIC_CLOUD,
     [](Lab &l){ l.ml("ammonia",10); l.heat(900); l.tick(); }},
    {"O2","O2",32,{.82f,.93f,1},false,CHEM_SPLINT_RELIGHT,
     [](Lab &l){ l.ml("H2O2-1M",4); l.ml("KI",1); }},
    {"CO2","CO2",44,{.88f,.90f,.92f},false,CHEM_SPLINT_EXTINGUISH,
     [](Lab &l){ l.ml("vinegar",20); l.g("baking-soda",.1); }},
    {"NO2","NO2",46,{.62f,.22f,.06f},true,CHEM_SPLINT_TOXIC_CLOUD,
     [](Lab &l){ l.ml("nitric-acid",10); l.g("Cu",.05); }},
    {"Cl2","Cl2",71,{.68f,.82f,.20f},true,CHEM_SPLINT_TOXIC_CLOUD,
     [](Lab &l){ l.ml("KMnO4",1); l.ml("HCl-1M",8); }}
  };
  for (const auto &sample : samples)
    for (int method : {CHEM_GAS_WATER_DISPLACEMENT, CHEM_GAS_UPWARD_AIR, CHEM_GAS_DOWNWARD_AIR}) {
      CAPTURE(sample.formula);
      CAPTURE(method);
      reset();
      REQUIRE(chemsim_vessel_reset(s,2,25));
      REQUIRE(chemsim_vessel_set_sealed(s,1,1) == 0);
      sample.generate(*this);
      const double produced = n(sample.product);
      REQUIRE(produced > 0);
      ChemGasTrapState a{};
      REQUIRE(chemsim_gas_collect_step(s,1,2,method,0,&a) == 0);
      CHECK(a.sealed == 1);
      CHECK(a.capacity_ml == 250);
      CHECK(a.method == CHEM_GAS_NONE);
      CHECK(a.collected_moles == 0);
      REQUIRE(chemsim_gas_collect_step(s,1,2,method,1,&a) == 0);
      CHECK(std::strcmp(a.gas_formula,sample.formula) == 0);
      CHECK(a.molar_mass == sample.mass);
      for (int i=0;i<3;++i) CHECK(a.gas_rgb[i] == sample.rgb[i]);
      CHECK(a.method == method);
      const bool absorbed = method == CHEM_GAS_WATER_DISPLACEMENT && sample.absorbed;
      const bool wrong = (method == CHEM_GAS_UPWARD_AIR && sample.mass < 29) ||
                         (method == CHEM_GAS_DOWNWARD_AIR && sample.mass > 29);
      const bool caught = !absorbed && !wrong;
      CHECK(a.water_absorbed == absorbed);
      CHECK(a.wrong_density == wrong);
      CHECK(a.purity == (caught ? 1.f : 0.f));
      CHECK(a.collected_moles == Approx(caught ? produced : 0.));
      CHECK(a.collected_ml == Approx(a.collected_moles * 24450.));
      int32_t result = -1;
      REQUIRE(chemsim_gas_test_splint(s,2,1,&result) == 0);
      CHECK(result == (caught ? sample.result : CHEM_SPLINT_NONE));
      REQUIRE(chemsim_gas_test_splint(s,2,0,&result) == 0);
      CHECK(result == (caught && sample.result != CHEM_SPLINT_RELIGHT ? sample.result : CHEM_SPLINT_NONE));
      ChemGasTrapState read{};
      REQUIRE(chemsim_gas_collect_step(s,1,2,CHEM_GAS_NONE,0,&read) == 0);
      CHECK(read.collected_moles == a.collected_moles);
      CHECK(read.method == method);
      CHECK(read.water_absorbed == absorbed);
      CHECK(read.wrong_density == wrong);
      CHECK(n(sample.product) == produced);
      REQUIRE(chemsim_vessel_reset(s,3,25));
      REQUIRE(chemsim_gas_collect_step(s,1,3,sample.mass > 29 ? CHEM_GAS_UPWARD_AIR : CHEM_GAS_DOWNWARD_AIR,1,&read) == 0);
      CHECK(read.collected_moles == 0);
    }
}

CASE("gas flow respects elapsed time, trap capacity and reset without replaying old yield") {
  REQUIRE(chemsim_vessel_reset(s,2,25));
  REQUIRE(chemsim_vessel_configure(s,2,20,0));
  REQUIRE(chemsim_vessel_set_sealed(s,1,1) == 0);
  ml("H2O2-1M",30);
  ml("KI",1);
  ChemGasTrapState a{};
  auto draw = [&](double dt) {
    REQUIRE(chemsim_gas_collect_step(s,1,2,CHEM_GAS_WATER_DISPLACEMENT,dt,&a) == 0);
    return a.collected_ml;
  };
  CHECK(draw(.02) == Approx(5));
  CHECK(draw(0) == Approx(5));
  CHECK(draw(.02) == Approx(10));
  CHECK(draw(.1) == Approx(20));
  CHECK(a.capacity_ml == 20);
  CHECK(a.collected_moles == Approx(20. / 24450.));
  CHECK_FALSE(chemsim_vessel_configure(s,2,10,0));
  CHECK(draw(2) == Approx(20));
  reset();
  CHECK(draw(0) == Approx(20));
  CHECK(a.sealed == 0);
  REQUIRE(chemsim_vessel_reset(s,2,25));
  CHECK(draw(0) == 0);
  CHECK(a.capacity_ml == 20);
  CHECK(a.gas_formula[0] == 0);
  CHECK(a.molar_mass == 0);
  CHECK(a.purity == 0);
  CHECK(a.method == CHEM_GAS_NONE);
  int32_t result = -1;
  CHECK(chemsim_gas_test_splint(s,2,1,&result) == 0);
  CHECK(result == CHEM_SPLINT_NONE);
  ml("H2O2-1M",30);
  ml("KI",1);
  tick(30,1);
  CHECK(draw(1) == 0);
}

CASE("sealed pressure survives ventilation and a working line relieves it") {
  REQUIRE(chemsim_vessel_reset(s,2,25));
  ChemSurfaceState f{};
  ChemGasTrapState a{};
  auto flags = [&] {
    REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
    return f.flags;
  };
  for (bool connected : {false,true}) {
    reset();
    REQUIRE(chemsim_vessel_set_sealed(s,1,1) == 0);
    CHECK(flags() == 0);
    ml("HCl-1M",4);
    g("Zn",.2);
    CHECK((flags() & CHEM_NARROW_WARNING) != 0);
    for (int i=0;i<10;++i) {
      tick(.1,1);
      REQUIRE(chemsim_gas_collect_step(s,1,2,CHEM_GAS_DOWNWARD_AIR,connected ? .1 : 0.,&a) == 0);
    }
    CHECK(bool(flags() & CHEM_HYDROGEN_BREAK) == !connected);
    CHECK(bool(snap().hazard_flags & CHEM_FLAMMABLE) == !connected);
    CHECK(a.collected_moles == Approx(connected ? .002 : 0.));
  }
  reset();
  CHECK(flags() == 0);
  REQUIRE(chemsim_vessel_set_sealed(s,1,1) == 0);
  ml("vinegar",20);
  g("eggshell",.1);
  tick(30,1);
  CHECK((flags() & CHEM_NARROW_WARNING) != 0);
  REQUIRE(chemsim_vessel_set_sealed(s,1,0) == 0);
  tick(30,1);
  CHECK(flags() == 0);
  CHECK(snap().bubble_rate_hz == 0);
}

CASE("a flowing outlet prevents pressure breaks until collection stops") {
  REQUIRE(chemsim_vessel_reset(s,2,25));
  REQUIRE(!chemsim_vessel_set_sealed(s,1,1));
  ml("HCl-1M",40);
  g("Zn",2);
  ChemGasTrapState a{};
  ChemSurfaceState f{};
  for (int step=0; step<10; ++step) {
    REQUIRE(!chemsim_gas_collect_step(s,1,2,CHEM_GAS_DOWNWARD_AIR,.1,&a));
    tick(.1);
    REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
    CHECK((f.flags & (CHEM_NARROW_WARNING | CHEM_HYDROGEN_BREAK)) == 0);
  }
  CHECK(a.collected_ml == Approx(250));
  tick(1);
  REQUIRE(chemsim_vessel_get_surface_state(s,1,&f));
  CHECK((f.flags & CHEM_HYDROGEN_BREAK) != 0);
}

CASE("gas mixtures use dominant moles, preserve contract yield and ignore steam") {
  REQUIRE(chemsim_vessel_reset(s,2,25));
  ChemGasTrapState a{};
  auto collect = [&] {
    REQUIRE(chemsim_gas_collect_step(s,1,2,CHEM_GAS_WATER_DISPLACEMENT,1,&a) == 0);
  };
  ml("water",10);
  heat(5000);
  collect();
  CHECK(a.collected_ml == 0);
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"citrate"));
  ml("NaHCO3",3);
  const double co2 = n("CO2");
  REQUIRE(co2 > .0029);
  ChemContractGrade grade{};
  collect();
  REQUIRE(!chemsim_contract_grade(s,1,"citrate",nullptr,0,&grade));
  CHECK(grade.score == 100);
  CHECK(a.collected_moles == Approx(co2));
  reset();
  ml("HCl-1M",4);
  g("Zn",.2);
  ml("H2O2-1M",2);
  ml("KI",1);
  collect();
  CHECK(a.collected_moles == Approx(co2 + .003));
  CHECK(std::strcmp(a.gas_formula,"CO2") == 0);
  CHECK(a.purity == Approx(co2 / (co2 + .003)));
  reset();
  ml("nitric-acid",10);
  g("Cu",.05);
  collect();
  CHECK(a.water_absorbed == 1);
  CHECK(a.collected_moles == Approx(co2 + .003));
  int32_t result = -1;
  REQUIRE(!chemsim_gas_test_splint(s,2,0,&result));
  CHECK(result == CHEM_SPLINT_EXTINGUISH);
}

CASE("invalid gas calls leave source, trap and outputs untouched") {
  REQUIRE(chemsim_vessel_reset(s,2,25));
  ml("HCl-1M",4);
  g("Zn",.2);
  ChemGasTrapState a{};
  a.capacity_ml = -1;
  int32_t result = -1;
  CHECK(chemsim_vessel_set_sealed(nullptr,1,1) != 0);
  CHECK(chemsim_vessel_set_sealed(s,3,1) != 0);
  CHECK(chemsim_vessel_set_sealed(s,1,2) != 0);
  CHECK(chemsim_gas_collect_step(nullptr,1,2,1,1,&a) != 0);
  CHECK(chemsim_gas_collect_step(s,1,2,1,1,nullptr) != 0);
  CHECK(chemsim_gas_collect_step(s,1,1,1,1,&a) != 0);
  CHECK(chemsim_gas_collect_step(s,-1,2,1,1,&a) != 0);
  CHECK(chemsim_gas_collect_step(s,3,2,1,0,&a) != 0);
  CHECK(chemsim_gas_collect_step(s,1,3,1,1,&a) != 0);
  for (int method : {-1,0,4}) CHECK(chemsim_gas_collect_step(s,1,2,method,1,&a) != 0);
  for (double dt : {-1.,double(NAN),double(INFINITY)}) CHECK(chemsim_gas_collect_step(s,1,2,1,dt,&a) != 0);
  CHECK(chemsim_gas_test_splint(nullptr,2,1,&result) != 0);
  CHECK(chemsim_gas_test_splint(s,2,1,nullptr) != 0);
  CHECK(chemsim_gas_test_splint(s,3,1,&result) != 0);
  CHECK(chemsim_gas_test_splint(s,2,-1,&result) != 0);
  CHECK(a.capacity_ml == -1);
  CHECK(result == -1);
  REQUIRE(!chemsim_gas_collect_step(s,1,2,CHEM_GAS_NONE,0,&a));
  CHECK(a.sealed == 0);
  CHECK(a.collected_ml == 0);
  REQUIRE(!chemsim_gas_collect_step(s,1,2,CHEM_GAS_WATER_DISPLACEMENT,1,&a));
  CHECK(a.collected_moles == Approx(.002));
}
