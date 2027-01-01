#include "state.hpp"
#include <algorithm>
#include <string_view>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <json.hpp>
#include <memory>
#include <numeric>
#include <set>
#include <sstream>
#include <tuple>
using namespace std;
namespace {
using RGB = array<float, 3>;
constexpr double gas_ml_per_mol = 24450.;
struct GasSpec {
  string_view product, formula;
  double mass;
  RGB rgb;
  bool absorbed;
  int hazards;
  ChemSplintResult splint;
};
constexpr GasSpec gases[] = {
    {"H2", "H2", 2., {.85f,.92f,1.f}, false, CHEM_FLAMMABLE, CHEM_SPLINT_POP},
    {"NH3gas", "NH3", 17., {.90f,.96f,.92f}, true, CHEM_TOXIC, CHEM_SPLINT_TOXIC_CLOUD},
    {"O2", "O2", 32., {.82f,.93f,1.f}, false, CHEM_OXIDIZER, CHEM_SPLINT_RELIGHT},
    {"CO2", "CO2", 44., {.88f,.90f,.92f}, false, 0, CHEM_SPLINT_EXTINGUISH},
    {"NO2", "NO2", 46., {.62f,.22f,.06f}, true, CHEM_TOXIC, CHEM_SPLINT_TOXIC_CLOUD},
    {"Cl2", "Cl2", 71., {.68f,.82f,.20f}, true, CHEM_TOXIC | CHEM_OXIDIZER, CHEM_SPLINT_TOXIC_CLOUD}};
static_assert(size(gases) == GasAmounts{}.size());
constexpr size_t hydrogen_index = 0;
static_assert(gases[hydrogen_index].product == "H2");
constexpr double h2_stress_moles = .00065, h2_stress_seconds = .85;

double gasCapacityMl(const Vessel &v) {
  return v.liquid_limit > 0 ? v.liquid_limit * 1000. : 250.;
}
double totalGas(const GasAmounts &amounts) {
  return accumulate(amounts.begin(), amounts.end(), 0.);
}
size_t dominantGas(const GasAmounts &amounts) {
  const auto peak = max_element(amounts.begin(), amounts.end());
  return *peak > 0 ? static_cast<size_t>(peak - amounts.begin()) : amounts.size();
}
int gasHazards(const GasAmounts &amounts) {
  int flags = 0;
  for (size_t i = 0; i < amounts.size(); ++i)
    if (amounts[i] > 0) flags |= gases[i].hazards;
  return flags;
}
double kw(double temp) {
  return 1e-14 *
         exp(6710 * (1 / 298.15 - 1 / (clamp(temp, 0., 150.) + 273.15)));
}
struct Balance {
  double charge = 0, strength = 0;
  void ion(double c, int z) {
    charge += c * z;
    strength += .5 * c * z * z;
  }
};
Balance balance(const Vessel &v, double h) {
  Balance b;
  b.ion(h, 1);
  b.ion(kw(v.temp) / h, -1);
  for (auto &[id, n] : v.mol) {
    double c = n / v.aqueous;
    if (id == "Li" || id == "Na" || id == "K")
      b.ion(c, 1);
    else if (id == "Cu" || id == "Fe2" || id == "Ni" || id == "Co" || id == "Ag") {
      // First aquo-ion hydrolysis M^z + H2O <=> MOH^(z-1) + H+.
      // MINTEQ v4 log K at 25 C, rounded for the ideal-activity solver.
      // Split only for charge and ionic strength, preserving analytical totals.
      const double ka = id == "Cu" ? 3.184e-8 : id == "Fe2" ? 4.009e-10 :
                        id == "Ni" ? 1.268e-10 : id == "Co" ? 2.009e-10 : 1.007e-12;
      const int z = id == "Ag" ? 1 : 2;
      const double hydrolysed = c * ka / (h + ka);
      b.ion(c - hydrolysed, z);
      b.ion(hydrolysed, z - 1);
    } else if (id == "Sr" || id == "Ca" || id == "Ba" || id == "Zn" ||
             id == "Mn" || id == "Pb" || id == "ammine" || id == "Mg" ||
             id == "Cd" || id == "FeSCN" || id == "violet" || id=="FeSal")
      b.ion(c, 2);
    else if (id == "Al" || id == "Cr")
      b.ion(c, 3);
    else if (id == "Cl" || id == "Br" || id == "I" || id == "NO3" ||
             id == "MnO4" || id == "aluminate" || id == "gluconate" || id == "SCN")
      b.ion(c, -1);
    else if (id == "ferrocyanide") b.ion(c, -4);
    else if (id == "ClO" || id == "nitrite" || id == "phenol" || id == "salicylic") {
      const double ka = id=="ClO" ? 2.95e-8 : id=="nitrite" ? 5.01e-4 : id=="phenol" ? 1.12e-10 : .00107;
      b.ion(c * ka / (h+ka), -1);
    } else if (id=="oxalic" || id=="citric" || id=="sulfite") {
      const bool cit = id=="citric", ox = id=="oxalic";
      double a = (cit ? 7.41e-4 : ox ? .05623 : .01549)/h;
      double d = a*(cit ? 1.738e-5 : ox ? 5.37e-5 : 6.31e-8)/h;
      double e = cit ? d*3.98e-7/h : 0;
      double f = c/(1+a+d+e);
      b.ion(f*a,-1); b.ion(f*d,-2); b.ion(f*e,-3);
    } else if (id == "zincate" || id=="dichromate" || id=="thio" || id=="tetrathionate" || id=="CoCl4")
      b.ion(c, -2);
    else if (id == "Ac")
      b.ion(c * 1.7378e-5 / (h + 1.7378e-5), -1);
    else if (id == "N")
      b.ion(c * h / (h + 5.6234e-10), 1);
    else if (id == "Fe3") {
      double a = c * h / (h + .00631);
      b.ion(a, 3);
      b.ion(c - a, 2);
    } else if (id == "SO4") {
      double a = c * h / (h + .012);
      b.ion(a, -1);
      b.ion(c - a, -2);
    } else if (id == "C" || id == "S" || id == "P") {
      double a = (id == "C" ? 4.467e-7 : id == "P" ? .00711 : 1e-7) / h;
      double d = a * (id == "C" ? 4.677e-11 : id == "P" ? 6.32e-8 : 1e-14) / h;
      double e = id == "P" ? d * 4.5e-13 / h : 0;
      double f = c / (1 + a + d + e);
      b.ion(f * a, -1);
      b.ion(f * d, -2);
      b.ion(f * e, -3);
    }
  }
  return b;
}
double hydrogen(const Vessel &v) {
  double lo = 1e-15, hi = 20;
  for (int i = 0; i < 64; ++i) {
    double mid = sqrt(lo * hi);
    if (balance(v, mid).charge < 0)
      lo = mid;
    else
      hi = mid;
  }
  return sqrt(lo * hi);
}
struct Mineral {
  const char *cation, *anion, *solid;
  int ratio;
  double ksp, ml;
  RGB color;
  int morphology;
  double grams_per_mole;
};
constexpr RGB white{1, 1, 1}, black{.04f, .04f, .04f};
constexpr Mineral minerals[] = {
    {"","","quartz",0,0,22.67,{.88f,.91f,1},4,60.084},
    {"","","pyrite",0,0,23.9,{.77f,.58f,.16f},4,119.975},
    {"","","malachite",0,0,55.28,{.015f,.57f,.22f},3,221.114},
    {"","","hematite",0,0,30.42,{.47f,.072f,.022f},3,159.687},
    {"","","charcoal",0,0,6.67,black,3,12.011},
    {"","","Ag3PO4",0,0,65.8,{1,.84f,.05f},3,418.575},
    {"","","Ca3(PO4)2",0,0,99.,white,3,310.174},
    {"Ag", "I", "AgI", 1, 8.3e-17, 41, {1, 1, .35f}, 4, 234.773},
    {"Ag", "Br", "AgBr", 1, 5e-13, 29, {1, 1, .8f}, 2, 187.772},
    {"Ag", "Cl", "AgCl", 1, 1.8e-10, 26, white, 2, 143.318},
    {"Ba", "SO4", "BaSO4", 1, 1.1e-10, 52, white, 3, 233.388},
    {"Pb", "I", "PbI2", 2, 8e-9, 75, {1, .8f, 0}, CHEM_MORPH_CRYSTALLINE, 461.01},
    {"Pb","S","PbS",1,3e-28,31,black,3,239.26},
    {"Cd","S","CdS",1,8e-27,30,{1,.85f,.04f},3,144.48},
    {"Mn","S","MnS",1,3e-14,22,{1,.58f,.64f},2,87.00},
    {"Zn","S","ZnS",1,2e-25,24,white,3,97.45},
    {"Fe2","OH","Fe(OH)2",2,4.9e-17,27,{.43f,.78f,.51f},1,89.86},
    {"Mg","OH","Mg(OH)2",2,5.6e-12,25,white,2,58.32},
    {"","","Prussian",0,0,480,{.003f,.025f,.23f},2,859.24},
    {"","","NiDMG",0,0,165,{.97f,.015f,.08f},2,288.92},
    {"","","MnO2",0,0,18,{.21f,.085f,.02f},3,86.94},
    {"","","sulfur",0,0,16,{1,.96f,.62f},3,32.06},
    {"Cu", "S", "CuS", 1, 6e-37, 20, black, 3, 95.606},
    {"Fe2", "S", "FeS", 1, 6e-19, 18, black, 3, 87.905},
    {"Ca", "C", "calcite", 1, 3.3e-9, 37, white, 3, 100.087},
    {"Cu", "OH", "blue", 2, 2.2e-20, 29, {.12f, .52f, 1}, 1, 97.56},
    {"Fe3", "OH", "rust", 3, 2.8e-39, 31, {.53f, .19f, .04f}, 2, 106.866},
    {"Al", "OH", "algel", 3, 1e-33, 32, white, 1, 78.003},
    {"Zn", "OH", "zngel", 2, 3e-17, 33, white, 1, 99.394},
    {"", "", "CuO", 0, 0, 12.6, black, 3, 79.545}};
struct Term {
  const char *id;
  double coefficient;
};
// Signed stoichiometry. Positive terms are products. Heat is J per mole of
// extent.
struct Chemistry {
  Vessel &v;
  double &n(const char *id) { return v.mol[id]; }
  double react(const char *eq, initializer_list<Term> terms, double heat = 0,
               double limit = 1e30) {
    double x = limit;
    for (auto [key, k] : terms)
      if (k < 0)
        x = min(x, v.get(key) / -k);
    if (x <= 1e-16)
      return 0;
    for (auto [key, k] : terms) {
      n(key) = max(0., n(key) + k * x);
      // Track actual stoichiometric products, including analytical pathways.
      if (k > 0)
        for (size_t i = 0; i < size(gases); ++i)
          if (gases[i].product == key) v.headspace[i] += k * x;
    }
    v.temp += heat * x / v.capacity;
    v.record(eq);
    return x;
  }
  void emit(double x, int flags, RGB rgb = white) {
    if (x <= 0)
      return;
    v.gas += x;
    v.hazard |= flags;
    if (rgb != white || v.plume == RGB{})
      v.plume = rgb;
  }
  void precipitate(const Mineral &m) {
    if (!m.ratio)
      return;
    double a = v.get(m.cation), b = v.get(m.anion), L = v.aqueous;
    if (!a || !b)
      return;
    auto q = [&](double x) {
      return (a - x) / L * pow((b - m.ratio * x) / L, m.ratio);
    };
    if (q(0) <= m.ksp)
      return;
    double lo = 0, hi = min(a, b / m.ratio);
    for (int i = 0; i < 60; i++) {
      double mid = (lo + hi) / 2;
      if (q(mid) > m.ksp)
        lo = mid;
      else
        hi = mid;
    }
    if (lo < 1e-13)
      return;
    n(m.cation) -= lo;
    n(m.anion) -= lo * m.ratio;
    n(m.solid) += lo;
    string formula = m.solid;
    if (formula == "PbI2")
      v.milestones |= CHEM_GOLDEN_RAIN;
    if (formula == "blue")
      formula = "Cu(OH)2";
    if (formula == "rust")
      formula = "Fe(OH)3";
    if (formula == "calcite")
      formula = "CaCO3";
    if (formula == "algel")
      formula = "Al(OH)3";
    if (formula == "zngel")
      formula = "Zn(OH)2";
    string ion = m.cation;
    if (ion == "Fe2" || ion == "Fe3")
      ion = "Fe";
    int z =
        ion == "Ag" ? 1 : (ion == "Al" || string(m.cation) == "Fe3" ? 3 : 2);
    string anion = m.anion;
    if (anion == "C") anion = "CO3";
    anion += z == m.ratio ? "-" : "(2-)";
    v.record(ion + (z == 1 ? "" : to_string(z)) + "+ + " +
                 (m.ratio == 1 ? "" : to_string(m.ratio)) + anion +
                 " -> " + formula + "(s)");
  }
  void run(double dt) {
    if (v.temp >= 100) {
      double x = react("Cu(OH)2 -> CuO + H2O",
                       {{"blue", -1}, {"CuO", 1}, {"H2O", 1}}, -10000);
      if (!v.aqueous)
        v.aqueous = x * .018015;
    }
    if (v.aqueous <= 0)
      return;
    // A shrinking sphere loses radius at a constant rate. Integrating the
    // radius analytically keeps the remaining moles independent of frame rate.
    // These rates tune the simulation's time scale. Never pre-consume a dose.
    auto surface_limit = [&](const char* metal, double speed) {
      if (!v.shape) return 1e30;
      if (dt<=0) return 0.;
      const double remaining=v.get(metal);
      const double r=max(0.,cbrt(remaining)-dt*speed);
      return .5*(remaining-r*r*r);
    };
    double sodium = react("2Na + 2H2O -> 2Na+ + 2OH- + H2",
               {{"NaMetal", -2}, {"H2O", -2}, {"Na", 2}, {"OH", 2}, {"H2", 1}},
               368000,surface_limit("NaMetal",.085));
    emit(sodium, CHEM_FLAMMABLE);
    if (sodium > 0) {
      v.milestones |= CHEM_SODIUM_WATER;
      v.flashes |= CHEM_SODIUM_WATER;
    }
    double potassium = react("2K + 2H2O -> 2K+ + 2OH- + H2",
               {{"KMetal", -2}, {"H2O", -2}, {"K", 2}, {"OH", 2}, {"H2", 1}},
               393000,surface_limit("KMetal",.114));
    emit(potassium, CHEM_FLAMMABLE);
    if (potassium > 0) {
      v.milestones |= CHEM_POTASSIUM_WATER;
      v.flashes |= CHEM_POTASSIUM_WATER;
    }
    if (v.shape && dt>0 && sodium+potassium>0) {
      v.h2_rate=(sodium+potassium)/dt;
      v.surface_h2+=sodium+potassium;
      if (!v.sealed && v.shape==CHEM_SHAPE_NARROW) {
        v.narrow_seconds+=dt;
        if (v.narrow_seconds>=h2_stress_seconds && v.surface_h2>h2_stress_moles)
          v.fracture|=CHEM_HYDROGEN_BREAK;
      }
    }
    react("CaO + H2O -> Ca(OH)2",
          {{"lime", -1}, {"H2O", -1}, {"portlandite", 1}}, 65200);
    react("Ca(OH)2 -> Ca2+ + 2OH-", {{"portlandite", -1}, {"Ca", 1}, {"OH", 2}},
          0, .021 * v.aqueous + v.get("H") / 2 - v.get("OH") / 2);
    double neutralized = react("H+ + OH- -> H2O", {{"H", -1}, {"OH", -1}, {"H2O", 1}}, 57300);
    react("NH3 + H+ -> NH4+", {{"H", -1}, {"boundN", 1}}, 51500,
          v.get("N") - v.get("boundN"));
    react("CH3COOH + OH- -> CH3COO- + H2O",
          {{"OH", -1}, {"boundAc", 1}, {"H2O", 1}}, 55200,
          v.get("Ac") - v.get("boundAc"));
    react("CH3COO- + H+ -> CH3COOH", {{"boundAc", -1}, {"H", -1}}, 2000);
    react("NH4+ + OH- -> NH3 + H2O", {{"boundN", -1}, {"OH", -1}, {"H2O", 1}},
          5800);
    react("Cu(OH)2 + 4NH3 -> [Cu(NH3)4]2+ + 2OH-",
          {{"blue", -1}, {"N", -4}, {"ammine", 1}, {"OH", 2}}, 0,
          (v.get("N") - v.get("boundN")) / 4);
    react("Cu2+ + 4NH3 -> [Cu(NH3)4]2+", {{"Cu", -1}, {"N", -4}, {"ammine", 1}},
          0, (v.get("N") - v.get("boundN")) / 4);
    react("[Cu(NH3)4]2+ + 4H+ -> Cu2+ + 4NH4+",
          {{"ammine", -1}, {"H", -4}, {"N", 4}, {"boundN", 4}, {"Cu", 1}});
    amphoteric();
    redox();
    if (v.aqueous) {
      emit(react("CaCO3 + 2CH3COOH -> Ca2+ + 2CH3COO- + CO2 + H2O",
           {{"calcite",-1},{"Ca",1},{"boundAc",2},{"CO2",1},{"H2O",1}},0,
           (v.get("Ac")-v.get("boundAc"))*.5),0);
      emit(react("Cu2(OH)2CO3 + 4H+ -> 2Cu2+ + CO2 + 3H2O",
           {{"malachite",-1},{"H",-4},{"Cu",2},{"CO2",1},{"H2O",3}}),0);
      emit(react("Cu2(OH)2CO3 + 4CH3COOH -> 2Cu2+ + 4CH3COO- + CO2 + 3H2O",
           {{"malachite",-1},{"Cu",2},{"boundAc",4},{"CO2",1},{"H2O",3}},0,
           (v.get("Ac")-v.get("boundAc"))*.25),0);
      react("Fe2O3 + 6H+ -> 2Fe3+ + 3H2O",
           {{"hematite",-1},{"H",-6},{"Fe3",2},{"H2O",3}},0,
           v.get("hematite")*(-expm1(-.14*dt)));
      // Saturable adsorption. Track bound iodine separately from dissolved I2.
      react("I2(aq) -> I2(ads)",{{"I2",-1},{"adsI",1}},0,v.get("charcoal")*.025-v.get("adsI"));
    }
    analytical(dt);
    for (auto &m : minerals)
      precipitate(m);
    amphoteric();
    emit(react("CaCO3 + 2H+ -> Ca2+ + CO2 + H2O",
               {{"calcite", -1}, {"H", -2}, {"Ca", 1}, {"CO2", 1}, {"H2O", 1}},
               15300),
         0);
    emit(react("CO3(2-) + 2H+ -> CO2 + H2O",
               {{"C", -1}, {"H", -2}, {"CO2", 1}, {"H2O", 1}}),
         0);
    emit(react("S2- + 2H+ -> H2S", {{"S", -1}, {"H", -2}, {"H2S", 1}}),
         CHEM_TOXIC);
    emit(react("Zn + 2H+ -> Zn2+ + H2",
               {{"ZnMetal", -1}, {"H", -2}, {"Zn", 1}, {"H2", 1}}, 154000),
         CHEM_FLAMMABLE);
    if (v.get("I") > 1e-9 * v.aqueous && v.get("peroxide")) {
      double oxygen = react("2H2O2 -> 2H2O + O2 (I- catalyst)",
                            {{"peroxide", -2}, {"H2O", 2}, {"O2", 1}}, 196000);
      emit(oxygen, CHEM_OXIDIZER);
      v.foam += oxygen;
      if (oxygen > 0)
        v.milestones |= CHEM_IODIDE_FOAM;
    } else if (dt > 0 && (v.get("catalyst") || v.temp > 60))
      emit(react("2H2O2 -> 2H2O + O2",
                 {{"peroxide", -2}, {"H2O", 2}, {"O2", 1}}, 196000,
                 v.get("peroxide") * (-expm1(-dt * .1)) / 2),
           CHEM_OXIDIZER);
    if (dt > 0 && v.get("N") && (v.temp > 40 || v.get("OH") > 1e-8)) {
      double free = v.get("N") * 5.6234e-10 / (hydrogen(v) + 5.6234e-10);
      emit(react("NH3(aq) -> NH3(g)", {{"N", -1}, {"NH3gas", 1}}, -23000,
                 free * (-expm1(-dt * .03))),
           CHEM_TOXIC);
      n("boundN") = min(n("N"), n("boundN"));
    }
    organic(dt);
    if (v.get("mirror") > 0)
      v.milestones |= CHEM_SILVER_MIRROR;
    if (neutralized > 0) {
      const double ph = -log10(hydrogen(v));
      if (ph >= 6.9 && ph <= 7.1)
        v.milestones |= CHEM_PRECISE_NEUTRALIZATION;
    }
  }

  void amphoteric() {
    // Reserve hydroxide needed by unprecipitated ions before using excess.
    double excess = v.get("OH") - 3 * v.get("Al") - 2 * v.get("Zn");
    react("Al(OH)3 + OH- -> [Al(OH)4]-",
          {{"algel", -1}, {"OH", -1}, {"aluminate", 1}}, 0, excess);
    react("Zn(OH)2 + 2OH- -> [Zn(OH)4]2-",
          {{"zngel", -1}, {"OH", -2}, {"zincate", 1}}, 0,
          (v.get("OH") - 3 * v.get("Al") - 2 * v.get("Zn")) / 2);
    react("[Al(OH)4]- + H+ -> Al(OH)3 + H2O",
          {{"aluminate", -1}, {"H", -1}, {"algel", 1}, {"H2O", 1}});
    react("[Zn(OH)4]2- + 2H+ -> Zn(OH)2 + 2H2O",
          {{"zincate", -1}, {"H", -2}, {"zngel", 1}, {"H2O", 2}});
    react("Al(OH)3 + 3H+ -> Al3+ + 3H2O",
          {{"algel", -1}, {"H", -3}, {"Al", 1}, {"H2O", 3}});
    react("Zn(OH)2 + 2H+ -> Zn2+ + 2H2O",
          {{"zngel", -1}, {"H", -2}, {"Zn", 1}, {"H2O", 2}});
    react("Cu(OH)2 + 2H+ -> Cu2+ + 2H2O",
          {{"blue", -1}, {"H", -2}, {"Cu", 1}, {"H2O", 2}});
  }
  void redox() {
    constexpr RGB brown{.68f, .22f, .055f};
    // Net acidification and disproportionation. Only NO2 enters the trap,
    // NO follows the same atmospheric oxidation path as dilute nitric acid.
    if (v.get("nitrite") && v.get("H"))
      emit(2 * react("2NO2- + 2H+ -> NO + NO2 + H2O",
                     {{"nitrite",-2},{"H",-2},{"NO",1},{"NO2",1},{"H2O",1}}),
           CHEM_TOXIC, brown);
    react("2MnO4- + 10I- + 16H+ -> 2Mn2+ + 5I2 + 8H2O", {{"MnO4", -2},
                                                         {"I", -10},
                                                         {"H", -16},
                                                         {"Mn", 2},
                                                         {"I2", 5},
                                                         {"H2O", 8}});
    react("2MnO4- + 10Fe2+ + 16H+ -> 2Mn2+ + 10Fe3+ + 8H2O", {{"MnO4", -2},
                                                              {"Fe2", -10},
                                                              {"H", -16},
                                                              {"Mn", 2},
                                                              {"Fe3", 10},
                                                              {"H2O", 8}});
    emit(
        5 * react("2MnO4- + 10Cl- + 16H+ -> 2Mn2+ + 5Cl2 + 8H2O", {{"MnO4", -2},
                                                                   {"Cl", -10},
                                                                   {"H", -16},
                                                                   {"Mn", 2},
                                                                   {"Cl2", 5},
                                                                   {"H2O", 8}}),
        CHEM_TOXIC | CHEM_OXIDIZER, {.72f, .83f, .13f});
    if (min(v.get("H"), v.get("NO3")) >= 6 * v.aqueous)
      emit(2 * react("Cu + 2NO3- + 4H+ -> Cu2+ + 2NO2 + 2H2O",
                     {{"CuMetal", -1},
                      {"NO3", -2},
                      {"H", -4},
                      {"Cu", 1},
                      {"NO2", 2},
                      {"H2O", 2}},
                     65000),
           CHEM_TOXIC, brown);
    else
      emit(2 * react("3Cu + 2NO3- + 8H+ -> 3Cu2+ + 2NO + 4H2O",
                     {{"CuMetal", -3},
                      {"NO3", -2},
                      {"H", -8},
                      {"Cu", 3},
                      {"NO", 2},
                      {"H2O", 4}},
                     350000),
           CHEM_TOXIC, brown);
    // NO is cumulative vessel output. At the mouth, air supplies 0.5 O2 per NO.
    if (v.get("NO") > 0) {
      n("mouthNO2") = v.get("NO");
      n("airO2Used") = .5 * v.get("NO");
    }
    if (v.temp >= 80 && v.get("SO4") >= 8 * v.aqueous)
      emit(react("Cu + SO4(2-) + 4H+ -> Cu2+ + SO2 + 2H2O", {{"CuMetal", -1},
                                                             {"SO4", -1},
                                                             {"H", -4},
                                                             {"Cu", 1},
                                                             {"SO2", 1},
                                                             {"H2O", 2}}),
           CHEM_TOXIC);
    react("Zn + Cu2+ -> Zn2+ + Cu",
          {{"ZnMetal", -1}, {"Cu", -1}, {"Zn", 1}, {"coating", 1}}, 218000);
  }
  void analytical(double dt);
  void phosphate(const char *metal, const char *solid, int ratio, double ksp);
  void organic(double dt) {
    // Idealized carbonization. Hydration dilutes the acid, limiting further
    // dehydration. The acid is not itself consumed as a stoichiometric reagent.
    if (v.get("sucrose") && v.get("H") >= 24 * v.aqueous &&
        v.get("SO4") >= 12 * v.aqueous) {
      const double bound = min(v.get("SO4"), v.get("H") / 2);
      const double extent = react("C12H22O11 -> 12C(s) + 11H2O",
          {{"sucrose",-1},{"charcoal",12},{"H2O",11}}, 0,
          (2 * bound - v.get("H2O")) / 11);
      const double hydrated = min(v.dilution, 11 * extent);
      v.temp += hydrated * 90000 / v.capacity;
      v.dilution -= hydrated;
    }
    if (v.get("H") > 0 && v.get("SO4") && v.temp >= 50 && dt > 0) {
      double x =
          react("CH3COOH + C2H5OH -> CH3COOC2H5 + H2O",
                {{"Ac", -1}, {"EtOH", -1}, {"ester", 1}, {"H2O", 1}}, 7000,
                min(v.get("Ac") - v.get("boundAc"), v.get("EtOH")) *
                    (-expm1(-.05 * dt)));
      v.aqueous -= x * .0977;
    }
    double limit = (v.get("N") - v.get("boundN")) / 3;
    if (limit <= 0 || !v.get("Ag") || hydrogen(v) > 1e-8)
      return;
    // In alkaline solution fructose interconverts with aldoses. The net
    // reducing-sugar pathway shares the silver and ammonia budgets.
    for (const char *sugar : {"glucose", "fructose"})
      limit -= react("C6H12O6 + 2Ag+ + 3NH3 + H2O -> C6H11O7- + 2Ag + 3NH4+",
                     {{sugar,-1},{"Ag",-2},{"H2O",-1},{"boundN",3},
                      {"mirror",2},{"gluconate",1}}, 0, limit);
    react("CH3CHO + 2Ag+ + 3NH3 + H2O -> CH3COO- + 2Ag + 3NH4+",
          {{"aldehyde", -1},
           {"Ag", -2},
           {"H2O", -1},
           {"boundN", 3},
           {"mirror", 2},
           {"Ac", 1},
           {"boundAc", 1}},
          0, limit);
  }
};
#include "analytical.inl"
void dissolve(Vessel &v, const Reagent &r, double x, bool dry) {
  for (auto &key : r.species)
    v.mol[key] += x;
  if (r.formula == "NH4Cl" || r.formula == "NH4NO3") {
    v.mol["boundN"] += x;
    if (dry) {
      v.temp -= x * (r.formula == "NH4Cl" ? 14800 : 25700) / v.capacity;
      if (x > 0 && r.formula == "NH4NO3" && v.temp < 10)
        v.milestones |= CHEM_COLD_DISSOLUTION;
    }
  }
  if (r.formula == "Pb(CH3COO)2") v.mol["boundAc"] += 2*x;
  if (r.formula == "NaHCO3") v.mol["bicarb"] += x;
  if (r.formula == "CH3COONa")
    v.mol["boundAc"] += x;
  if (r.formula == "H2SO4" && !dry)
    v.dilution += x;
}

double liquidVolume(const Vessel &v) {
  return v.aqueous + organicVolume(v);
}

bool fitsLiquid(const Vessel &v) {
  return v.liquid_limit == 0 || liquidVolume(v) <= v.liquid_limit + 1e-12;
}

void dissolveDry(const ChemLabSim &sim, Vessel &v, double dt, double stir) {
  if (v.aqueous <= 0)
    return;
  for (auto entry = v.dry.begin(); entry != v.dry.end();) {
    const auto &reagent = sim.catalog.at(entry->first);
    // A finite solubility is specified for molecular crystals. Residue remains
    // available to dissolve after dilution, extraction or consumption of solute.
    if (reagent.solubility_g_l > 0) {
      const double room = reagent.solubility_g_l * v.aqueous / reagent.mass -
                          v.get(reagent.species.front().c_str());
      if (room < entry->second) {
        if (room > 0) {
          dissolve(v, reagent, room, true);
          entry->second -= room;
        }
        ++entry;
        continue;
      }
    }
    if (v.gradual_glucose && reagent.species.front() == "glucose") {
      const double k = .22 + .85 * stir;
      // Grinding increases the effective surface area of its own portion.
      // Mixing coarse and fine portions must not change the coarse rate.
      const double fine = min(entry->second, v.fine_dry_mol);
      const double fast = fine * -expm1(-dt * k * 3.);
      const double amount = fast + (entry->second-fine) * -expm1(-dt*k);
      v.fine_dry_mol = max(0., fine-fast);
      if (entry->second - amount > 1e-12) {
        if (amount > 0)
          dissolve(v, reagent, amount, true);
        entry->second -= amount;
        ++entry;
        continue;
      }
    }
    if (reagent.species.front()=="glucose") v.fine_dry_mol = 0;
    dissolve(v, reagent, entry->second, true);
    entry = v.dry.erase(entry);
  }
}

void dose(ChemLabSim &sim, Vessel &v, string id, double amount, bool volume) {
  const bool supply = id.ends_with("-supply");
  if (supply) id.resize(id.size()-7);
  if (id=="DMG") id="dimethylglyoxime";
  bool stock = false;
  for (string suffix : {"-1m", "-1M", "-stock", "-1.0M", "-1.0m"})
    if (id.ends_with(suffix)) {
      stock = true;
      id.resize(id.size() - suffix.size());
      break;
    }
  auto &r = sim.catalog.at(id);
  // Bare volume keys and -1M remain available for prepared ABI standards.
  // A cabinet supply is the actual material, never an implicit solution.
  if (supply && (stock || (volume && !r.fraction)))
    throw invalid_argument("solid supply requires grams");
  stock |= volume && !r.fraction;
  double density = stock ? 1.05 : r.density;
  double grams = volume ? amount * density : amount;
  double ml = grams / density;
  double x = stock ? ml * .001 : grams * (r.fraction ? r.fraction : 1) / r.mass;
  double water = stock ? grams - x * r.mass : grams * (1 - r.fraction);
  auto &key = r.species.front();
  bool solid = key == "NaMetal" || key == "KMetal" || key == "CuMetal" ||
               key == "ZnMetal" || key == "calcite" || key == "lime" ||
               key == "blue" || key == "portlandite" || key == "catalyst";
  solid |= key.ends_with("Metal") || key=="quartz" || key=="pyrite" ||
           key=="malachite" || key=="hematite" || key=="charcoal" || key=="sulfur";
  const bool organic = key=="ester" || key=="hexane" || key=="toluene";
  if (stock && (solid || organic || key == "H2O"))
    throw invalid_argument("no stock");
  v.capacity += grams * (stock || key == "H2O" ? 4.18 : r.fraction ? 2.5 : .8);
  if (solid || organic)
    v.mol[key] += x;
  else if (!stock && !r.fraction) {
    v.dry[id] += x;
    dissolveDry(sim, v, 0, 0);
  } else {
    v.aqueous += ml * .001;
    v.mol["H2O"] += water / 18.015;
    dissolve(v, r, x, false);
    if (stock && r.formula == "H2SO4")
      v.dilution -= x;
    dissolveDry(sim, v, 0, 0);
  }
  if (!fitsLiquid(v))
    throw invalid_argument("liquid capacity");
  if (v.dilution > 0) {
    double dilute =
        min(v.dilution, max(0., (v.get("H2O") - .12 * v.get("SO4")) / 10 -
                                    (v.get("SO4") - v.dilution)));
    v.temp += dilute * 90000 / v.capacity;
    v.dilution -= dilute;
  }
  Chemistry{v}.run(0);
  auto task=sim.contracts.find(v.contract);
  if (task!=sim.contracts.end() && !task->second.test_product.empty() &&
      v.get(task->second.test_product.c_str())>1e-8) v.evidence|=CHEM_REACTION;
}
void optics(ChemVesselVisualSnapshot &s, int indicator) {
  auto transition = [&](double pk) { return 1 / (1 + pow(10., pk - s.ph)); };
  auto blend = [&](RGB a, RGB b, double t) {
    for (int i = 0; i < 3; i++)
      s.absorbance_rgb[i] += static_cast<float>(a[i] * (1 - t) + b[i] * t);
  };
  constexpr RGB red{0, 1, 1}, yellow{0, 0, 1}, blue{1, .5, 0}, green{1, 0, 1};
  switch (indicator) {
  case CHEM_IND_PHENOLPHTHALEIN:
    blend({}, {0, 1, .3f}, transition(9.3));
    break;
  case CHEM_IND_METHYL_ORANGE:
    blend(red, yellow, transition(3.7));
    break;
  case CHEM_IND_BROMOTHYMOL_BLUE:
    blend(yellow, blue, transition(7.1));
    break;
  case CHEM_IND_UNIVERSAL:
    if (s.ph < 5)
      blend(red, yellow, transition(3));
    else if (s.ph < 7)
      blend(yellow, green, transition(6));
    else if (s.ph < 10)
      blend(green, blue, transition(8.5));
    else
      blend(blue, {.4f, 1, 0}, transition(11));
    break;
  }
}
ChemVesselVisualSnapshot snapshot(const ChemLabSim &sim, const Vessel &v) {
  ChemVesselVisualSnapshot s{};
  auto n = [&](const char *key) { return v.get(key); };
  s.temperature_c = v.temp;
  s.ph = 7;
  double layer = organicVolume(v);
  s.liquid_volume_litres = liquidVolume(v);
  if (layer)
    s.organic_layer_fraction = static_cast<float>(layer / s.liquid_volume_litres);
  if (layer && n("Iorg"))
    for (int i=0;i<3;++i)
      s.organic_absorbance_rgb[i]=float(sim.optics.at("Iorg").rgb[i]*n("Iorg")/layer);
  if (v.aqueous) {
    double h = hydrogen(v);
    s.ph = -log10(h);
    s.ionic_strength_molar = balance(v, h).strength;
    auto absorb = [&](const char *id, RGB eps) {
      for (int i = 0; i < 3; i++)
        s.absorbance_rgb[i] += static_cast<float>(eps[i] * n(id) / v.aqueous);
    };
    for (const auto &[id, optical] : sim.optics)
      if (id!="Iorg") absorb(id.c_str(), optical.rgb);
    optics(s, v.indicator);
  }
  s.viscosity_cp = static_cast<float>(.89 * exp(clamp(.023 * (25 - v.temp), -4., 4.)) +
                   .08 * s.ionic_strength_molar);
  s.refractive_index = static_cast<float>(1.333 + .009 * s.ionic_strength_molar);
  s.solid_volume_litres =
      .001 *
      (7.09 * (n("CuMetal") + n("coating")) + 9.16 * n("ZnMetal") +
       14*n("MgMetal")+7.1*n("FeMetal")+10*n("AlMetal")+10.3*n("AgMetal")+
       16.8 * n("lime") + 33.5 * n("portlandite") + 10.3 * n("mirror") +
       23.75 * n("NaMetal") + 45.36 * n("KMetal") + 17.35 * n("catalyst"));
  int dryHazards = 0;
  double largestDry = 0;
  for (auto &[id, x] : v.dry) {
    auto &r = sim.catalog.at(id);
    if (x > 0) dryHazards |= r.dry_hazards;
    // Legacy records share a placeholder density. Use anhydrous crystal
    // densities (g/mL) for dry volume only, preserving stock dosing.
    static constexpr pair<const char *, double> crystals[] = {
        {"Pb(NO3)2", 4.53}, {"KI", 3.13}, {"NH4NO3", 1.72},
        {"BaCl2", 3.856}, {"CaCl2", 2.15}};
    double density = r.density;
    if (density == 2)
      for (auto [formula, value] : crystals)
        if (r.formula == formula)
          density = value;
    const auto dryVolume = .001 * x * r.mass / density;
    s.solid_volume_litres += dryVolume;
    if (dryVolume > largestDry) {
      // Reuse the solid layer's appearance without reporting a chemical
      // precipitate or clouding a clear solution. Actual precipitates win.
      largestDry = dryVolume;
      s.precipitate_morphology = CHEM_MORPH_CRYSTALLINE;
      copy_n(r.solid_rgb.begin(), 3, s.precipitate_rgb);
    }
  }
  double largest = 0;
  for (auto &m : minerals) {
    double vol = n(m.solid) * m.ml * .001;
    s.solid_volume_litres += vol;
    s.precipitate_height_m += static_cast<float>(vol * .4);
    if (vol > largest) {
      largest = vol;
      s.precipitate_morphology = m.morphology;
      copy_n(m.color.begin(), 3, s.precipitate_rgb);
      copy_n(m.color.begin(), 3, s.scatter_tint_rgb);
    }
  }
  s.turbidity = static_cast<float>(1 - exp(-2000 * s.precipitate_height_m));
  s.silver_mirror_coverage = static_cast<float>(-expm1(-500 * n("mirror")));
  s.metal_coating_coverage = static_cast<float>(-expm1(-200 * n("coating")));
  if (n("coating")) {
    s.metal_coating_rgb[0] = .85f;
    s.metal_coating_rgb[1] = .45f;
    s.metal_coating_rgb[2] = .24f;
  }
  s.bubble_rate_hz = static_cast<float>(80 * (-expm1(-200 * v.gas)));
  copy_n(v.plume.begin(), 3, s.gas_plume_rgb);
  s.gas_plume_opacity = static_cast<float>(-expm1(-100 * v.foam));
  if (v.hazard & CHEM_TOXIC)
    s.gas_plume_opacity = static_cast<float>(-expm1(-500 * v.gas));
  const int risks = ((n("hexane")+n("toluene")+n("methanol")+n("isopropanol")+n("acetone")+n("EtOH"))>0 ? CHEM_FLAMMABLE : 0) |
      ((n("MnO4")+n("dichromate")+n("ClO")+n("nitrite")+n("peroxide"))>1e-12 ? CHEM_OXIDIZER : 0) |
      ((n("Cd")+n("Pb")+n("Co")+n("Ni")+n("CoCl4")+n("phenol")+n("methanol")+n("dichromate")+n("nitrite"))>1e-9 ? CHEM_TOXIC : 0);
  s.hazard_flags = risks | dryHazards | v.hazard | gasHazards(v.trap.moles) | (v.temp > 60 ? CHEM_HOT : 0) |
                   (s.ph < 2 || s.ph > 12 ? CHEM_CORROSIVE : 0);
  // Condensed steam is separate from the chemical gas and trap budgets.
  // Gas-specific colors and risk tracking take priority over steam.
  if (v.mist > 0 && v.aqueous > 0 && n("H2O") > 0 && v.temp > 92 && !(s.hazard_flags & CHEM_TOXIC)) {
    const float t = static_cast<float>(clamp((v.temp - 92.) / 8., 0., 1.));
    const float mist = static_cast<float>(v.mist) * .46f * t * t * (3.f - 2.f * t);
    if (mist > s.gas_plume_opacity) {
      s.gas_plume_opacity = mist;
      s.gas_plume_rgb[0] = .84f;
      s.gas_plume_rgb[1] = .92f;
      s.gas_plume_rgb[2] = 1.f;
    }
    s.bubble_rate_hz = max(s.bubble_rate_hz, static_cast<float>(v.mist) * 32.f * clamp((t - .75f) * 4.f, 0.f, 1.f));
  }
  return s;
}

// Atmospheric boiling approximation. Resolve glass stress and endothermic
// reactions first, then spend only excess sensible heat on vaporization.
// A sealed sample retains its condensate. Steam is never a collectible gas.
void boil(Vessel &v) {
  const double water = v.get("H2O") * 18.015;
  if (v.temp <= 100 || v.aqueous <= 0 || water <= 0) return;
  const double grams = min(water, (v.temp - 100.) * v.capacity / 2257.);
  v.temp = 100.;
  v.mist = 1;
  if (v.sealed || grams <= 1e-12) return;
  v.mol.at("H2O") = (water - grams) / 18.015;
  v.capacity = max(12., v.capacity - 4.18 * grams);
  // Keep non-water liquids (including concentrated acid) after the last
  // drop. The nominal volume of dissolved salts vanishes at dry-down.
  const double solvent = v.get("EtOH") + v.get("methanol") + v.get("isopropanol") +
      v.get("acetone") + v.get("Ac") + v.get("peroxide") + v.dilution;
  const double volatile_litres = solvent > 0 ? min(v.aqueous, water * .001) : v.aqueous;
  v.aqueous = max(0., v.aqueous - volatile_litres * (grams / water));
  if (grams == water) v.mist = 0;
}

template <typename F> int mutate(ChemLabSim *sim, int id, F action) try {
  if (!sim || id < 0)
    return 0;
  auto &original = sim->vessels.at(id);
  Vessel next = original;
  action(next);
  if (!isfinite(next.temp) || next.temp <= -273.15 || next.aqueous < 0)
    return 0;
  // Newly supplied heat can replenish suspended droplets. High residual
  // temperature alone must not defeat ventilation after a transient reaction.
  if (next.aqueous <= 0 || next.temp <= 92)
    next.mist = 0;
  else if (next.temp > original.temp)
    next.mist = 1;
  if (next.shape && next.aqueous>0) {
    next.thermal_load+=abs(next.temp-original.temp);
    if (next.thermal_load>=85.) next.fracture|=CHEM_THERMAL_BREAK;
  }
  boil(next);
  original = std::move(next);
  return 1;
} catch (...) {
  return 0;
}
bool valid(double x) { return isfinite(x) && x >= 0 && x <= 1e9; }

Vessel emptyVessel(const ChemLabSim &sim, int id) {
  Vessel next;
  if (auto previous = sim.vessels.find(id); previous != sim.vessels.end()) {
    next.liquid_limit = previous->second.liquid_limit;
    next.gradual_glucose = previous->second.gradual_glucose;
    next.shape = previous->second.shape;
  }
  return next;
}

using Json = nlohmann::json;

// Retain machine-readable ids, but label the simulated species and pools in
// the same notation as equations. Don't double-count internal bookkeeping.
string speciesFormula(const string &id) {
  static constexpr pair<string_view, string_view> labels[] = {
    {"FeSCN","[Fe(SCN)]2+"},{"SCN","SCN-"},{"ferrocyanide","[Fe(CN)6]4-"},
    {"Prussian","Fe4[Fe(CN)6]3(s)"},{"NiDMG","Ni(DMG-H)2(s)"},{"Ni","Ni2+"},{"Cr","Cr3+"},
    {"Co","Co2+"},{"CoCl4","[CoCl4]2-"},{"dichromate","Cr2O7(2-)"},{"thio","S2O3(2-)"},
    {"tetrathionate","S4O6(2-)"},{"ClO","ClO-"},{"Mg","Mg2+"},{"Cd","Cd2+"},{"sulfur","S(s)"},
    {"Ag3PO4","Ag3PO4(s)"},{"Ca3(PO4)2","Ca3(PO4)2(s)"},
    {"nitrite","NO2-"},{"sulfite","SO3(2-)"},{"Iorg","I2(org)"},{"starchI","(C6H10O5)n.I2"},
    {"starch","(C6H10O5)n"},{"oxalic","H2C2O4"},{"citric","C6H8O7"},{"salicylic","C7H6O3"},
    {"phenol","C6H5OH"},{"violet","[Fe(OC6H5)]2+"},{"FeSal","[Fe(C7H5O3)]2+"},
    {"sucrose","C12H22O11"},{"fructose","C6H12O6"},{"acetone","C3H6O"},{"methanol","CH3OH"},
    {"isopropanol","C3H7OH"},{"hexane","C6H14"},{"toluene","C7H8"},{"bicarb",""},{"citEq",""},
    {"salEq",""},{"oxEq",""},{"FeMetal","Fe(s)"},{"AlMetal","Al(s)"},{"AgMetal","Ag(s)"},{"MgMetal","Mg(s)"},
    {"Ag", "Ag+"}, {"K", "K+"}, {"Li", "Li+"}, {"Na", "Na+"},
    {"Al", "Al3+"}, {"Fe3", "Fe3+"}, {"Fe2", "Fe2+"}, {"Mn", "Mn2+"},
    {"Ca", "Ca2+"}, {"Ba", "Ba2+"}, {"Sr", "Sr2+"}, {"Pb", "Pb2+"},
    {"Cu", "Cu2+"}, {"Zn", "Zn2+"}, {"H", "H+"}, {"OH", "OH-"},
    {"Cl", "Cl-"}, {"I", "I-"}, {"Br", "Br-"}, {"NO3", "NO3-"},
    {"MnO4", "MnO4-"}, {"SO4", "HSO4- / SO4(2-)"},
    {"N", "NH3 / NH4+"}, {"Ac", "CH3COOH / CH3COO-"},
    {"P", "H3PO4 / H2PO4- / HPO4(2-) / PO4(3-)"},
    {"C", "H2CO3 / HCO3- / CO3(2-)"}, {"S", "H2S / HS- / S(2-)"},
    {"ammine", "[Cu(NH3)4]2+"}, {"zincate", "[Zn(OH)4]2-"},
    {"aluminate", "[Al(OH)4]-"}, {"blue", "Cu(OH)2(s)"},
    {"algel", "Al(OH)3(s)"}, {"zngel", "Zn(OH)2(s)"}, {"rust", "Fe(OH)3(s)"},
    {"portlandite", "Ca(OH)2(s)"}, {"catalyst", "MnO2(s)"}, {"lime", "CaO(s)"},
    {"quartz","SiO2(s)"},{"pyrite","FeS2(s)"},{"malachite","Cu2(OH)2CO3(s)"},
    {"hematite","Fe2O3(s)"},{"charcoal","C(s)"},{"adsI","I2(ads)"},{"calcite", "CaCO3(s)"}, {"mirror", "Ag(s)"}, {"coating", "Cu(s)"},
    {"NaMetal", "Na(s)"}, {"KMetal", "K(s)"}, {"CuMetal", "Cu(s)"}, {"ZnMetal", "Zn(s)"},
    {"EtOH", "C2H5OH"}, {"ester", "CH3COOC2H5"}, {"glucose", "C6H12O6"},
    {"aldehyde", "CH3CHO"}, {"peroxide", "H2O2"}, {"gluconate", "C6H11O7-"},
    {"NH3gas", "NH3(g)"}, {"boundN", ""}, {"boundAc", ""},
    {"mouthNO2", ""}, {"airO2Used", ""}
  };
  for (auto [key, label] : labels)
    if (key == id) return string(label);
  return id;
}

void prepareSample(ChemLabSim &sim, Vessel &sample, const Contract &c) {
  // The client receives an already prepared standard. Subsequent additions
  // by the player still use this vessel's timed glucose dissolution model.
  const bool gradual = sample.gradual_glucose;
  sample.gradual_glucose = false;
  for (const auto &[key, ml] : c.setup) {
    if (!valid(ml) || !ml) throw invalid_argument("invalid setup volume");
    dose(sim, sample, key, ml, true);
  }
  for (const auto &[key, grams] : c.setup_g) {
    if (!valid(grams) || !grams || sim.catalog.at(key).fraction)
      throw invalid_argument("invalid setup powder");
    dose(sim, sample, key, grams, false);
  }
  sample.gradual_glucose = gradual;
}
void loadContracts(ChemLabSim &sim, const Json &data) {
  size_t order = 0;
  for (const auto &row : data)
    try {
      Contract c;
      c.order = order++;
      auto id = row.at("id").get<string>();
      row.at("type").get_to(c.type);
      c.chapter=row.value("chapter",1);
      c.unlock=row.value("unlock",0);
      c.multi=row.value("multi",false);
      c.required=row.value("required",0u);
      c.indicator=row.value("indicator",0);
      if (c.indicator<0 || c.indicator>4) continue;
      c.reagents=row.value("reagents","");
      c.mass=row.value("mass",0.);
      c.test_product=row.value("test_product","");
      if (c.chapter<1 || c.chapter>5) continue;
      row.at("title").get_to(c.title);
      row.at("setup_ml").get_to(c.setup);
      if (row.contains("setup_g")) row.at("setup_g").get_to(c.setup_g);
      if (id.empty() || c.setup.empty())
        continue;
      Vessel sample;
      prepareSample(sim, sample, c);
      if (c.type == "forensic") {
        row.at("answers").get_to(c.answers);
        if (c.answers.empty())
          continue;
      } else if (c.type == "synthesis") {
        row.at("target").get_to(c.target);
        row.at("target_moles").get_to(c.goal);
        row.at("min_purity").get_to(c.purity);
        c.molarity = row.value("target_molar", 0.);
        c.requires_collection = row.value("requires_collection", false);
        c.requires_milling = row.value("requires_milling", false);
        if (c.requires_milling && c.target!="glucose") continue;
        c.target_distillate_ml = row.value("target_distillate_ml",0.);
        if (c.molarity < 0 || !valid(c.target_distillate_ml)) continue;
        c.yield_tolerance = row.value("yield_tolerance", 0.);
        if (c.yield_tolerance < 0 || c.yield_tolerance > .05)
          continue;
        row.at("spectators").get_to(c.spectators);
        if (c.goal <= 0 || c.purity <= 0 || c.purity > 1)
          continue;
        if (row.contains("ph_range")) {
          row.at("ph_range").get_to(c.ph);
          if (c.ph.size() != 2 || c.ph[0] > c.ph[1])
            continue;
        }
      } else
        continue;
      sim.contracts.emplace(id, std::move(c));
    } catch (const exception &) {
      // A bad optional career entry must not disable the sandbox.
      continue;
    }
}
int writeText(const string &text, char *buf, size_t size) {
  if (!buf || !size)
    return 1;
  if (size <= text.size()) {
    *buf = 0;
    return 1;
  }
  memcpy(buf, text.c_str(), text.size() + 1);
  return 0;
}
} // namespace
static ChemLabSim *createCatalog(Json data, const Json &contracts) {
  if (!data.is_array() || !contracts.is_array()) return nullptr;
  auto sim = make_unique<ChemLabSim>();
  Json supplies=Json::array();
  for (auto &item : data) {
    Reagent r{item.at("formula"), item.at("molar_mass"), item.at("density"),
              item.at("mass_fraction"), item.at("species")};
    const string container=item.at("container"), phase=item.at("phase");
    const bool jar=container=="powder" || container=="alkali";
    if ((!jar && container!="clear" && container!="amber") ||
        jar!=(phase=="solid") || jar!=(r.fraction==0) ||
        (!jar && phase!="solution" && phase!="liquid") ||
        item.contains("supplied_phase") || item.contains("stock_molar")) return nullptr;
    r.solubility_g_l=item.value("solubility_g_l",0.);
    if (!valid(r.solubility_g_l) || (r.solubility_g_l && (!jar || r.species.size()!=1))) return nullptr;
    for (const auto &symbol : item.at("ghs")) {
      if (symbol=="toxic") r.dry_hazards |= CHEM_TOXIC;
      if (symbol=="oxidizer") r.dry_hazards |= CHEM_OXIDIZER;
      if (symbol=="corrosion") r.dry_hazards |= CHEM_CORROSIVE;
      if (symbol=="flame") r.dry_hazards |= CHEM_FLAMMABLE;
    }
    const auto tint=item.value("stock_rgb",std::string("FFFFFF"));
    if (tint.size()!=6 || !all_of(tint.begin(),tint.end(),[](unsigned char ch){return isxdigit(ch);})) return nullptr;
    for (size_t i=0; i<3; ++i) {
      const double c = stoi(tint.substr(2*i,2),nullptr,16)/255.;
      r.solid_rgb[i] = static_cast<float>(c<=.04045 ? c/12.92 : pow((c+.055)/1.055,2.4));
    }
    supplies.push_back({{"stock_rgb",tint},{"id",item.at("id")},{"formula",r.formula},
        {"container",container},{"phase",phase},{"molar",0.}});
    for (auto field : {"optics","products"}) {
      if (!item.contains(field)) continue;
      for (auto &[key,value] : item.at(field).items()) {
        OpticalSpecies optical{};
        value.at(0).get_to(optical.rgb);
        for (const auto& band : value.at(1)) {
          Band b{band.at(0),band.at(1),band.at(2)};
          if (b.sigma<=0 || b.epsilon<0) return nullptr;
          optical.bands.push_back(b);
        }
        sim->optics.emplace(key,std::move(optical));
      }
    }
    if (r.mass <= 0 || r.density <= 0 || r.fraction < 0 || r.fraction > 1 ||
        r.species.empty())
      return nullptr;
    if (!sim->catalog.emplace(item.at("id").get<string>(), r).second)
      return nullptr;
    sim->catalog.emplace(r.formula, r);
  }
  for (auto [alias, name] : {pair{"aluminium-chloride", "AlCl3"},
                             {"iron-chloride", "FeCl3"},
                             {"iron-sulfate", "FeSO4"},
                             {"ferrous-sulfate", "FeSO4"},
                             {"copper-ii-sulfate", "CuSO4"},
                             {"organic-lab-glucose", "glucose"},
                             {"organic-lab-ethanol", "ethanol"},
                             {"organic-lab-acetic-acid", "acetic-acid"}})
    if (sim->catalog.contains(name)) sim->catalog.emplace(alias, sim->catalog.at(name));
  sim->supplies=supplies.dump();
  loadContracts(*sim, contracts);
  return sim.release();
}
ChemLabSim *chemsim_create_from_memory(const char *reagents, const char *contracts) try {
  if (!reagents || !contracts) return nullptr;
  return createCatalog(Json::parse(reagents), Json::parse(contracts));
} catch (...) {
  return nullptr;
}
ChemLabSim *chemsim_create(const char *dir) try {
  if (!dir) return nullptr;
  const filesystem::path path(u8string(dir, dir + strlen(dir)));
  ifstream file(path / "reagents.json"), career(path / "contracts.json");
  auto contracts = Json::parse(career, nullptr, false);
  // Preserve the file API's optional career catalog.
  return createCatalog(Json::parse(file), contracts.is_array() ? contracts : Json::array());
} catch (...) {
  return nullptr;
}
void chemsim_destroy(ChemLabSim *sim) { delete sim; }
ChemLabSim *chemsim_clone(const ChemLabSim *source) try {
  return source ? new ChemLabSim(*source) : nullptr;
} catch (...) {
  return nullptr;
}
int32_t chemsim_vessel_reset(ChemLabSim *sim, int32_t id, double t) try {
  if (!sim || id < 0 || !isfinite(t) || t <= -273.15 || t > 1e6)
    return 0;
  Vessel v = emptyVessel(*sim, id);
  v.temp = t;
  sim->vessels.insert_or_assign(id, std::move(v));
  return 1;
} catch (...) {
  return 0;
}
int32_t chemsim_vessel_add_reagent(ChemLabSim *s, int32_t id, const char *key,
                                   double g) {
  return key && valid(g) && g > 0 &&
         mutate(s, id, [&](Vessel &v) { dose(*s, v, key, g, false); });
}
int32_t chemsim_vessel_dose_volume_ml(ChemLabSim *s, int32_t id,
                                      const char *key, double ml) {
  return key && valid(ml) && ml > 0 &&
         mutate(s, id, [&](Vessel &v) { dose(*s, v, key, ml, true); });
}
int32_t chemsim_vessel_set_indicator(ChemLabSim *s, int32_t id, int32_t i) {
  return i >= 0 && i <= 4 && mutate(s, id, [&](Vessel &v) { v.indicator = i; });
}
int32_t chemsim_vessel_apply_heat_watts(ChemLabSim *s, int32_t id, double w,
                                        double dt) {
  return valid(abs(w)) && valid(dt) && mutate(s, id, [&](Vessel &v) {
           v.temp += w * dt / v.capacity;
           Chemistry{v}.run(0);
         });
}
int32_t chemsim_vessel_tick(ChemLabSim *s, int32_t id, double dt,
                            double ambient, int32_t hood) {
  return chemsim_vessel_tick_controlled(s, id, dt, ambient, hood, ambient, 0, 0);
}
static void recordDrop(Vessel &v,double ml) {
    if (v.titration.empty()) return;
    if (v.titration.size()>=8192) {
      // Keep the baseline and the most recent half at full resolution.
      for (size_t i=1;i<=2048;++i) v.titration[i]=v.titration[2*i];
      v.titration.erase(v.titration.begin()+2049,v.titration.begin()+4097);
    }
    v.titration.push_back({v.titration.back().ml+ml,-log10(hydrogen(v))});
}

static int32_t transferLiquid(ChemLabSim *source, int32_t from, ChemLabSim *receiver,
                              int32_t to, double ml, bool pipette) try {
  if (!source || !receiver || !valid(ml) || ml < .001 ||
      (source == receiver && from == to)) return 0;
  auto &original = source->vessels.at(from);
  auto &target = receiver->vessels.at(to);
  Vessel a = original, b = target;
  if (ml > a.aqueous*1000 + 1e-9 || organicVolume(a) > 0 || a.indicator) return 0;
  if (pipette && !a.dry.empty()) return 0;
  const double fraction = abs(ml-a.aqueous*1000.) <= 1e-9 ? 1. : min(1., ml*.001 / a.aqueous);
  // Only species explicitly modelled as dissolved pass through the filter.
  static constexpr string_view dissolved[] = {
      "H2O","Ag","K","Li","Na","Al","Fe3","Fe2","Mn","Ca","Ba","Sr","Pb",
      "Cu","Zn","H","OH","Cl","I","Br","NO3","MnO4","SO4","N","Ac","P",
      "C","S","ammine","zincate","aluminate","EtOH","glucose","aldehyde",
      "peroxide","gluconate","boundN","boundAc","I2","FeSCN","SCN","ferrocyanide","DMG","Ni","Co","CoCl4","Cr",
      "dichromate","thio","tetrathionate","ClO","Mg","Cd","nitrite","sulfite","oxalic","citric",
      "salicylic","phenol","violet","FeSal","sucrose","fructose","acetone","methanol","isopropanol",
      "bicarb","citEq","salEq","oxEq"};
  for (auto &[key,n] : a.mol) {
    if (find(begin(dissolved), end(dissolved), key) == end(dissolved)) continue;
    double moved = n * fraction;
    b.mol[key] += moved;
    n -= moved;
  }
  const double volume = a.aqueous*fraction;
  const double capacity = min(a.capacity-12.,volume*4180.);
  b.temp += (a.temp-b.temp)*capacity/(b.capacity+capacity);
  a.capacity -= capacity;
  b.capacity += capacity;
  b.dilution += a.dilution*fraction;
  a.dilution *= 1-fraction;
  a.aqueous -= volume;
  b.aqueous += volume;
  b.blind |= a.blind;
  if (!fitsLiquid(b)) return 0;
  dissolveDry(*receiver,b,0,0);
  Chemistry{b}.run(0);
  boil(b);
  if (!fitsLiquid(b) || !isfinite(b.temp) || b.temp<=-273.15 || b.aqueous<0) return 0;
  if (pipette) {
    // A transfer pipette cannot substitute for filtration of a suspension.
    for (const auto& m : minerals)
      if (a.get(m.solid)>1e-9) return 0;
    recordDrop(b,volume*1000.);
  } else {
    for (const auto& m : minerals)
      if (a.get(m.solid)>1e-9) a.evidence |= CHEM_FILTER;
  }
  original = std::move(a);
  target = std::move(b);
  return 1;
} catch (...) {
  return 0;
}

int32_t chemsim_filter_ml(ChemLabSim *source, int32_t from, ChemLabSim *receiver,
                          int32_t to, double ml) {
  return transferLiquid(source,from,receiver,to,ml,false);
}
int32_t chemsim_pipette_transfer_ml(ChemLabSim *source, int32_t from, ChemLabSim *receiver,
                                    int32_t to, double ml) {
  return !transferLiquid(source,from,receiver,to,ml,true);
}

int32_t chemsim_filter_recover(ChemLabSim *source, int32_t from,
                                 ChemLabSim *receiver, int32_t to,
                                 ChemLabSim *dish, int32_t plate, double *dry_grams) try {
  if (!source || !receiver || !dish || !dry_grams) return 0;
  auto &sample = source->vessels.at(from);
  auto &filtrate = receiver->vessels.at(to);
  auto &residue = dish->vessels.at(plate);
  auto empty = [](const Vessel &v) {
    return v.contract.empty() && v.aqueous == 0 && v.dry.empty() && !v.indicator &&
           !v.gas && !v.hazard && !totalGas(v.trap.moles) &&
           none_of(v.mol.begin(),v.mol.end(),[](const auto &e){ return e.second>0; });
  };
  if (&sample==&residue || &sample==&filtrate || &filtrate==&residue ||
      !empty(filtrate) || !empty(residue) || sample.gas || sample.hazard || totalGas(sample.trap.moles) ||
      !sample.dry.empty() || !sample.aqueous || sample.indicator) return 0;

  // Stage this one-off operation, reusing the same solubility and thermal
  // model as aliquot transfers. Filtered mass excludes all dissolved species.
  ChemLabSim work;
  work.catalog = receiver->catalog;
  work.vessels.emplace(0,sample);
  work.vessels.emplace(1,filtrate);
  if (!chemsim_filter_ml(&work,0,&work,1,sample.aqueous*1000.)) return 0;
  auto &solids = work.vessels.at(0);
  double grams = 0;
  for (const auto &[key,amount] : solids.mol) {
    if (amount <= 0) continue;
    auto m = find_if(begin(minerals),end(minerals),[&](const Mineral &x) { return key==x.solid; });
    if (m==end(minerals)) return 0;
    grams += amount*m->grams_per_mole;
  }
  if (grams<=1e-9 || !isfinite(grams) || grams>5.) return 0;
  if (!sample.contract.empty()) {
    const bool dispatch=sample.contract=="@dispatch";
    if (dispatch || source->contracts.at(sample.contract).multi) {
      auto &liquid=work.vessels.at(1);
      liquid.contract=sample.contract;
      liquid.evidence=solids.evidence;
      solids.contract.clear();
    } else {
      const auto &target = source->contracts.at(sample.contract).target;
      if (!dish->contracts.contains(sample.contract) || solids.get(target.c_str())<=0) return 0;
    }
  }
  Vessel reset = emptyVessel(*source,from);
  solids.liquid_limit = residue.liquid_limit;
  solids.gradual_glucose = residue.gradual_glucose;
  solids.collected = true;
  sample = std::move(reset);
  filtrate = std::move(work.vessels.at(1));
  residue = std::move(solids);
  *dry_grams = grams;
  return 1;
} catch (...) { return 0; }

int32_t chemsim_distill_water_ml(ChemLabSim *source, int32_t from, ChemLabSim *receiver,
                                   int32_t to, double ml, double *total_ml) try {
  if (!source || !receiver || !total_ml || !valid(ml) || ml<=0) return 0;
  auto &original = source->vessels.at(from);
  auto &destination = receiver->vessels.at(to);
  if (&original==&destination || !destination.contract.empty()) return 0;
  auto compatible = [](const Vessel &v, bool salt) {
    if (!v.dry.empty() || v.indicator || v.hazard || v.gas || totalGas(v.trap.moles) || v.temp>60) return false;
    for (const auto &[key,n] : v.mol)
      if (n>1e-14 && key!="H2O" && !(salt && (key=="Na" || key=="Cl"))) return false;
    return true;
  };
  if (!compatible(original,true) || !compatible(destination,false) ||
      original.get("Na")<=0 || abs(original.get("Na")-original.get("Cl"))>1e-10) return 0;
  const auto &water = source->catalog.at("water");
  const double grams = ml*water.density, mol = grams/water.mass;
  if (original.aqueous*1000.-ml < 5.-1e-9 || original.get("H2O")<=mol ||
      original.capacity-4.18*grams < 12. || !valid(original.recovered_ml+ml)) return 0;
  Vessel a = original, b = destination;
  a.aqueous -= ml*.001;
  a.mol.at("H2O") -= mol;
  a.capacity -= 4.18*grams;
  a.recovered_ml += ml;
  // The self-contained instrument returns condensate at the feed temperature.
  // Heating and cooling stages are abstracted, no rate prediction is intended.
  b.temp += (a.temp-b.temp)*grams*4.18/(b.capacity+grams*4.18);
  b.aqueous += ml*.001;
  b.mol["H2O"] += mol;
  b.capacity += grams*4.18;
  if (!fitsLiquid(b) || !isfinite(b.temp)) return 0;
  a.record("H2O(l) -> H2O(g) -> H2O(l)");
  original = std::move(a);
  destination = std::move(b);
  *total_ml = original.recovered_ml;
  return 1;
} catch (...) { return 0; }

int32_t chemsim_vessel_add_milled_sample(ChemLabSim *s,int32_t id,const char *key,double grams) {
  if (!key || string_view(key)!="glucose" || !(grams>0) || !valid(grams)) return 0;
  return mutate(s,id,[&](Vessel &v) {
    const double amount = grams/s->catalog.at(key).mass;
    dose(*s,v,key,grams,false);
    v.milled_total_mol += amount;
    if (v.gradual_glucose || !v.aqueous) v.fine_dry_mol += amount;
  });
}

int32_t chemsim_vessel_configure(ChemLabSim *s, int32_t id, double capacity_ml,
                                int32_t gradual_glucose) {
  return valid(capacity_ml) && mutate(s, id, [&](Vessel &v) {
           v.liquid_limit = capacity_ml * .001;
           v.gradual_glucose = gradual_glucose != 0;
           if (!fitsLiquid(v) || totalGas(v.trap.moles) * gas_ml_per_mol > gasCapacityMl(v) + 1e-9)
             throw invalid_argument("liquid capacity");
         });
}
int32_t chemsim_vessel_tick_controlled(ChemLabSim *s, int32_t id, double dt,
                                      double ambient, int32_t hood, double target,
                                      double watts, double stir) {
  return valid(dt) && valid(abs(ambient)) && ambient > -273.15 &&
         valid(abs(target)) && target > -273.15 && valid(watts) &&
         isfinite(stir) && stir >= 0 && stir <= 1 &&
         mutate(s, id, [&](Vessel &v) {
           const double retention = exp(-dt * (hood ? 4 : 1));
           const double gas_retention = v.sealed ? 1. : retention;
           v.h2_rate=0;
           v.thermal_load*=exp(-dt*1.8);
           v.surface_h2*=gas_retention;
           if (v.surface_h2<1e-10) v.surface_h2=0;
           if (v.surface_h2<1e-6) v.narrow_seconds=0;
           v.foam *= retention;
           v.gas *= gas_retention;
           for (double &amount : v.headspace) amount *= gas_retention;
           v.mist *= retention;
           if (v.mist < 1e-6) v.mist = 0;
           if (v.gas < 1e-10) {
             v.gas = 0;
             v.headspace = {};
             v.hazard = 0;
             v.plume = {};
           }
           dissolveDry(*s, v, dt, stir);
           Chemistry{v}.run(dt);
           // Reuse the game's narrow-neck stress limits for an obstructed
           // stopper, including legacy vessels and non-alkali H2 sources.
           if (dt > 0 && v.outlet_ticks > 0) --v.outlet_ticks;
           if (v.sealed && !v.outlet_ticks && v.headspace[hydrogen_index] > h2_stress_moles) {
             v.sealed_h2_seconds += dt;
             if (v.sealed_h2_seconds >= h2_stress_seconds) v.fracture |= CHEM_HYDROGEN_BREAK;
           } else v.sealed_h2_seconds = 0;
           constexpr double cooling = 1.8;
           const double response = -expm1(-dt * cooling / v.capacity);
           const double passive = v.temp + (ambient - v.temp) * response;
           v.temp = watts > 0 && liquidVolume(v) > 0
               ? max(passive, min(target, passive + watts / cooling * response))
               : passive;
           if (watts > 0 && dt > 0 && v.temp > passive && v.temp > 92 && v.aqueous > 0)
             v.mist = 1;
         });
}
int32_t chemsim_vessel_get_visual_snapshot(const ChemLabSim *s, int32_t id,
                                           ChemVesselVisualSnapshot *out) try {
  if (!s || !out)
    return 0;
  *out = snapshot(*s, s->vessels.at(id));
  return 1;
} catch (...) {
  return 0;
}
int32_t chemsim_vessel_get_last_equation_utf8(const ChemLabSim *s, int32_t id,
                                              char *buf, size_t len) try {
  if (!s || !buf || !len)
    return 0;
  buf[0] = 0;
  if (s->vessels.at(id).blind) return 1;
  auto &eq = s->vessels.at(id).equation;
  if (len <= eq.size())
    return 0;
  memcpy(buf, eq.c_str(), eq.size() + 1);
  return 1;
} catch (...) {
  return 0;
}
int32_t chemsim_vessel_get_flame_rgb(const ChemLabSim *s, int32_t id,
                                     float rgb[3], float *intensity) {
  return chemsim_vessel_flame_test(s, id, rgb, intensity, nullptr);
}

int32_t chemsim_vessel_flame_test(const ChemLabSim *s, int32_t id, float rgb[3],
                                 float *intensity, uint32_t *signature) try {
  if (signature) *signature = 0;
  if (!s || !rgb || !intensity)
    return 1;
  const auto &v = s->vessels.at(id);
  struct Flame {
    const char *ion;
    RGB color;
    uint32_t bit;
  };
  static constexpr Flame flames[] = {
      {"Na", {1, .76f, .04f}, CHEM_FLAME_NA},
      {"K", {.77f, .48f, 1}, CHEM_FLAME_K},
      {"Cu", {.03f, 1, .45f}, CHEM_FLAME_CU},
      {"Sr", {1, .02f, .08f}, CHEM_FLAME_SR},
      {"Ba", {.54f, 1, .08f}, CHEM_FLAME_BA},
      {"Li", {.88f, .01f, .21f}, CHEM_FLAME_LI},
      {"Ca", {1, .32f, .03f}, CHEM_FLAME_CA}};
  uint32_t spectrum = 0;
  double strongest = 0;
  RGB color{};
  for (auto &f : flames) {
    double amount = v.get(f.ion);
    if (amount > strongest) {
      strongest = amount;
      color = f.color;
      spectrum = f.bit;
    }
  }
  copy_n(color.begin(), 3, rgb);
  *intensity =
      v.aqueous ? static_cast<float>(-expm1(-50 * strongest / v.aqueous)) : 0;
  if (signature && *intensity >= .01f) *signature = spectrum;
  return 0;
} catch (...) {
  return 1;
}

int32_t chemsim_vessel_get_composition_json_utf8(const ChemLabSim *s,
                                                 int32_t id, char *buf,
                                                 size_t size) try {
  if (!s)
    return 1;
  const auto &v = s->vessels.at(id);
  if (v.blind) {
    if (buf && size) buf[0]=0;
    return 1;
  }
  auto a = snapshot(*s, v);
  Json j = {{"ph", a.ph},
            {"temperature_c", a.temperature_c},
            {"volume_litres", a.liquid_volume_litres},
            {"last_equation", v.equation},
            {"species", Json::array()}};
  for (const auto &[key, n] : v.mol)
    if (n > 0)
    {
      Json item = {{"id", key}, {"moles", n}, {"formula", speciesFormula(key)}};
      if (v.aqueous > 0 && (key == "glucose" || key == "Na" || key == "Cl" ||
          key == "K" || key == "I" || key == "Cu" || key == "Ag" || key == "ammine"))
        item["molar"] = n / v.aqueous;
      if (key == "glucose") item["grams"] = n * s->catalog.at("glucose").mass;
      j["species"].push_back(item);
    }
  for (const auto &[key, n] : v.dry)
    j["species"].push_back({{"id", key}, {"moles", n}, {"dry", true}, {"grams", n*s->catalog.at(key).mass},
                            {"formula", s->catalog.at(key).formula + "(s)"}});
  return writeText(j.dump(), buf, size);
} catch (...) {
  return 1;
}

int32_t chemsim_contract_list_json_utf8(const ChemLabSim *s, char *buf,
                                        size_t size) try {
  if (!s)
    return 1;
  Json list = Json::array();
  vector<const decltype(s->contracts)::value_type *> rows;
  rows.reserve(s->contracts.size());
  for (const auto &row : s->contracts) rows.push_back(&row);
  sort(rows.begin(), rows.end(), [](const auto *a, const auto *b) {
    const auto &x = a->second, &y = b->second;
    return tie(x.chapter, x.unlock, x.order) < tie(y.chapter, y.unlock, y.order);
  });
  for (const auto *row : rows) {
    const auto &[id, c] = *row;
    Json entry = {{"id", id}, {"type", c.type}, {"title", c.title},{"chapter",c.chapter},{"unlock",c.unlock},{"required",c.required},{"multi",c.multi}};
    if (!c.reagents.empty()) entry["reagents"]=c.reagents;
    if (c.indicator) entry["indicator"]=c.indicator;
    if (c.type == "synthesis") {
      entry["target"] = c.target;
      if (c.molarity) entry["target_molar"] = c.molarity;
      if (c.target_distillate_ml) entry["target_distillate_ml"] = c.target_distillate_ml;
      if (c.requires_collection) entry["requires_collection"] = true;
      if (c.yield_tolerance) entry["yield_tolerance"] = c.yield_tolerance;
      if (c.requires_milling) entry["requires_milling"] = true;
      entry["target_moles"] = c.goal;
      entry["min_purity"] = c.purity;
      if (!c.ph.empty())
        entry["ph_range"] = c.ph;
    }
    list.push_back(entry);
  }
  return writeText(list.dump(), buf, size);
} catch (...) {
  return 1;
}

int32_t chemsim_career_start(ChemLabSim *s, int32_t id, const char *key,
                               int32_t completed, int32_t replay, int32_t forensic) try {
  if (!s || !key || completed<0 || (replay!=0 && replay!=1) || (forensic!=0 && forensic!=1)) return 1;
  const auto& job=s->contracts.at(key);
  if ((job.type=="forensic")!=bool(forensic) || (!replay && completed<job.unlock)) return 1;
  return chemsim_contract_setup_vessel(s,id,key);
} catch (...) { return 1; }

int32_t chemsim_contract_setup_vessel(ChemLabSim *s, int32_t id,
                                      const char *key) try {
  if (!s || !key || id < 0)
    return 1;
  const auto &c = s->contracts.at(key);
  Vessel v = emptyVessel(*s, id);
  v.contract = key;
  v.indicator=c.indicator;
  prepareSample(*s, v, c);
  s->vessels.insert_or_assign(id, std::move(v));
  return 0;
} catch (...) {
  return 1;
}

int32_t chemsim_contract_evaluate(const ChemLabSim *s, int32_t id,
                                  const char *key, const char *guess,
                                  double *score, char *buf, size_t size) {
  return chemsim_contract_evaluate_details(s, id, key, guess, score, buf, size, nullptr);
}

uint32_t chemsim_vessel_take_flashes(ChemLabSim *s, int32_t id) try {
  if (!s) return 0;
  auto &v = s->vessels.at(id);
  const uint32_t pending = v.flashes;
  v.flashes = 0;
  return pending;
} catch (...) {
  return 0;
}

uint32_t chemsim_vessel_milestones(const ChemLabSim *s, int32_t id) try {
  return s ? s->vessels.at(id).milestones : 0;
} catch (...) {
  return 0;
}

int32_t chemsim_vessel_discovery_utf8(const ChemLabSim *s, int32_t id,
                                       int32_t index, char *buf, size_t size) try {
  if (!s || !buf || !size || index < 0)
    return -1;
  buf[0] = 0;
  if (s->vessels.at(id).blind) return 1;
  const auto &history = s->vessels.at(id).discoveries;
  if (static_cast<size_t>(index) >= history.size())
    return 1;
  return writeText(history[index], buf, size) ? -1 : 0;
} catch (...) {
  return -1;
}

static std::pair<double,double> productAmounts(const auto& v, const auto& c) {
    // Dissolved NaCl is represented by paired spectator ions.
    bool salt = c.target == "NaCl";
    double made =
        salt ? min(v.get("Na"), v.get("Cl")) : v.get(c.target.c_str());
    double impurity = 0;
    for (auto &[k, n] : v.mol) {
      if (k == "H2O" || k == c.target ||
          find(c.spectators.begin(), c.spectators.end(), k) !=
              c.spectators.end())
        continue;
      impurity += salt && (k == "Na" || k == "Cl") ? n - made : n;
    }
    for (const auto &[dryId, amount] : v.dry) impurity += amount;
    return {made,impurity};
}

int32_t chemsim_contract_assay(const ChemLabSim *s, int32_t id, const char *key,
                                double *grams, double *goal_grams, double *molar,
                                double *goal_molar, double *impurity_mmol) try {
  if (!s || !key || !grams || !goal_grams || !molar || !goal_molar || !impurity_mmol)
    return 1;
  const auto &v = s->vessels.at(id);
  const auto &c = s->contracts.at(key);
  if (v.contract != key || c.type != "synthesis") return 1;
  const auto [made, impurity] = productAmounts(v,c);
  // Formula mass of the precipitate, ion pair or complex, in g/mol.
  const double mass = c.target == "calcite" ? s->catalog.at("calcium-carbonate").mass :
                      c.target == "glucose" ? s->catalog.at("glucose").mass :
                      c.target == "PbI2" ? 461.01 : c.target == "NaCl" ? 58.44 :
                      c.target == "ammine" ? 131.67 : c.mass;
  if (!mass) return 1;
  *grams = made * mass;
  *goal_grams = c.goal * mass;
  *molar = v.aqueous > 0 && c.target != "PbI2" && c.target != "calcite" ? made / v.aqueous : -1.;
  *goal_molar = c.molarity;
  *impurity_mmol = impurity * 1000.;
  return 0;
} catch (...) { return 1; }

#include "instruments.inl"
#include "dispatch.inl"

static int32_t evaluateContract(const ChemLabSim *s, int32_t id,
                                  const char *key, const char *guess,
                                  double *score, char *buf, size_t size,
                                  double *out_purity, ChemContractGrade &grade) try {
  if (!s || !key || !score)
    return 1;
  const auto &v = s->vessels.at(id);
  if (v.contract != key)
    return 1;
  const auto &c = s->contracts.at(key);
  auto criterion = [&](uint32_t bit, bool pass) {
    grade.applicable |= bit;
    if (pass) grade.passed |= bit;
  };
  double result = 0, purity = 0;
  string feedback;
  if (c.type == "forensic") {
    if (!guess)
      return 1;
    if (c.multi) {
      ChemEndlessGrade g{};
      if (identify(c.answers,guess,g) && g.exact) result=100;
    } else {
      const auto answer = ionKey(guess);
      if (!answer.empty() && any_of(c.answers.begin(), c.answers.end(),
          [&](const auto &a) { return ionKey(a) == answer; })) result=100;
    }
    if ((v.evidence & c.required)!=c.required) result=0;
    criterion(CHEM_IDENTIFICATION, result == 100);
    feedback = result ? "Correct identification." : "Check the sample again.";
  } else {
    const auto [made, impurity] = productAmounts(v,c);
    purity = made ? made / (made + impurity) : 0;
    double yield = min(1., made / c.goal);
    // Allow equilibrium-limited yield only where the catalog specifies it.
    // Keep the measured yield in feedback and enforce the full purity floor.
    const double credited = yield + 1e-12 >= 1. - c.yield_tolerance ? 1. : yield;
    grade.delta_mmol = (made - c.goal) * 1000;
    grade.delta_purity_pct = (purity - c.purity) * 100;
    criterion(CHEM_PURITY, purity >= c.purity);
    criterion(CHEM_AMOUNT, c.molarity ? abs(made / c.goal - 1) <= .002 : credited >= 1.);
    result = 100 * credited * min(1., purity / c.purity);
    if (c.molarity) {
      // A standard must meet both the specified amount and concentration.
      const double actual = v.aqueous ? made / v.aqueous : 0;
      grade.delta_molar = actual - c.molarity;
      criterion(CHEM_MOLARITY, abs(actual / c.molarity - 1) <= .002);
      const double error = max(abs(actual / c.molarity - 1), abs(made / c.goal - 1));
      result = 100 * (error <= .002 ? 1. : max(0., 1. - error)) * min(1., purity / c.purity);
    }
    if (c.requires_milling) criterion(CHEM_MILLING, v.milled_total_mol+1e-12 >= c.goal*.998);
    if (c.requires_milling && !(grade.passed & CHEM_MILLING))
      result = min(result,95.*v.milled_total_mol/c.goal);
    if (c.target_distillate_ml>0) {
      double error = abs(v.recovered_ml/c.target_distillate_ml-1);
      grade.delta_ml = v.recovered_ml - c.target_distillate_ml;
      criterion(CHEM_DISTILLATE, error <= .002);
      result = min(result,100.*(error<=.002 ? 1. : max(0.,1.-error)));
    }
    if (c.requires_collection) criterion(CHEM_COLLECTION, v.collected);
    if (c.requires_collection && !v.collected) result = min(95.,result);
    feedback = "Yield " + to_string(100 * yield) + "%, purity " +
               to_string(100 * purity) + "%.";
    if (!c.ph.empty()) {
      double ph = snapshot(*s, v).ph;
      grade.delta_ph = ph - std::clamp(ph, c.ph[0], c.ph[1]);
      criterion(CHEM_PH_RANGE, grade.delta_ph == 0);
      if (!(grade.passed & CHEM_PH_RANGE)) {
        result = 0;
        feedback += " Outside target pH.";
      }
    }
  }
  if (writeText(feedback, buf, size))
    return 1;
  if (out_purity) *out_purity = purity;
  *score = result;
  return 0;
} catch (...) {
  return 1;
}

int32_t chemsim_contract_evaluate_details(const ChemLabSim *s, int32_t id,
    const char *key, const char *guess, double *score, char *buf, size_t size,
    double *out_purity) {
  ChemContractGrade grade{};
  return evaluateContract(s,id,key,guess,score,buf,size,out_purity,grade);
}

int32_t chemsim_contract_grade(const ChemLabSim *s, int32_t id, const char *key,
                               const char *guess, int32_t incident, ChemContractGrade *out) {
  if (!out) return 1;
  ChemContractGrade grade{};
  char feedback[512]{};
  if (evaluateContract(s,id,key,guess,&grade.score,feedback,sizeof feedback,&grade.purity,grade))
    return 1;
  grade.safety_points = incident ? 0 : 25;
  *out = grade;
  return 0;
}

uint32_t chemsim_equation_groups(const char *equation) {
  if (!equation) return 0;
  const std::string_view eq(equation);
  // Match the stable archive notation, including pre-metadata profiles.
  auto arrow = eq.find(" -> ");
  size_t width = 4;
  if (arrow == eq.npos) { arrow = eq.find(" <=> "); width = 5; }
  if (arrow == eq.npos) { arrow = eq.find(" ⇌ "); width = string_view(" ⇌ ").size(); }
  if (arrow == eq.npos) { arrow = eq.find(" → "); width = string_view(" → ").size(); }
  if (arrow == eq.npos) return CHEM_OTHER;
  const auto lhs = eq.substr(0, arrow), rhs = eq.substr(arrow + width);
  uint32_t groups = 0;
  if (rhs.find("(s)")!=rhs.npos || rhs.starts_with("Al(OH)3 +") || rhs.starts_with("Zn(OH)2 +"))
    groups |= CHEM_PRECIPITATION;
  if (lhs.starts_with("MnO4-") || lhs.starts_with("Cr2O7") || lhs.starts_with("ClO-") || lhs.starts_with("2NO2-") ||
      lhs.starts_with("I2 + 2S2O3") || lhs.starts_with("Mg +") || lhs.starts_with("Fe +") ||
      lhs.starts_with("2Al +") || lhs.starts_with("2MnO4-") || lhs.starts_with("Cu + ") || lhs.starts_with("3Cu + ") ||
      lhs.starts_with("Zn + ") || lhs.starts_with("2H2O2") || lhs.starts_with("2Na + ") ||
      lhs.starts_with("2K + ") || lhs.find("2Ag+ + 3NH3") != lhs.npos)
    groups |= CHEM_REDOX;
  if (!(groups & CHEM_REDOX) && !(groups & CHEM_PRECIPITATION) &&
      (lhs.find("H+") != lhs.npos || lhs.ends_with("OH-") || lhs.starts_with("CaO + ")))
    groups |= CHEM_ACID_BASE;
  // Match whole products after any coefficient. CaCl2, NO2- and H2O2
  // must not masquerade as gases.
  for (auto rest = rhs; !rest.empty();) {
    const auto end = rest.find(" + ");
    auto token = rest.substr(0,end);
    while (!token.empty() && token.front()>='0' && token.front()<='9') token.remove_prefix(1);
    token = token.substr(0,token.find(' '));
    if (token.ends_with("(g)") || token == "H2" || token == "CO2" || token == "O2" ||
        token == "H2S" || token == "Cl2" || token == "NO" || token == "NO2" || token == "SO2") {
      groups |= CHEM_GAS_FORMATION;
      break;
    }
    if (end == rest.npos) break;
    rest.remove_prefix(end+3);
  }
  return groups ? groups : static_cast<uint32_t>(CHEM_OTHER);
}

int32_t chemsim_liquid_rgb(const ChemVesselVisualSnapshot *v, float rgb[3]) {
  if (!v || !rgb || !(v->liquid_volume_litres > 0)) return 1;
  for (int i=0; i<3; ++i)
    rgb[i] = std::lerp(std::exp(-v->absorbance_rgb[i]), v->scatter_tint_rgb[i],
                       std::clamp(v->turbidity,0.f,1.f));
  return 0;
}

int32_t chemsim_vessel_set_shape(ChemLabSim *s,int32_t id,int32_t shape) {
  if (!s || id<0 || shape<CHEM_SHAPE_LEGACY || shape>CHEM_SHAPE_NARROW) return 0;
  const auto it=s->vessels.find(id);
  if (it==s->vessels.end()) return 0;
  auto& v=it->second;
  if (v.get("NaMetal")>0 || v.get("KMetal")>0 || v.surface_h2>0 || v.fracture) return 0;
  v.shape=shape;
  return 1;
}

int32_t chemsim_vessel_get_surface_state(const ChemLabSim *s,int32_t id,ChemSurfaceState *out) {
  if (!out) return 0;
  *out={};
  if (!s || id<0) return 0;
  const auto it=s->vessels.find(id);
  if (it==s->vessels.end()) return 0;
  const auto& v=it->second;
  out->flags=v.fracture;
  if (v.sealed && !v.outlet_ticks && v.gas > 1e-10) out->flags |= CHEM_NARROW_WARNING;
  // Dissolved toxic species alone never trigger a vapour alarm.
  if ((v.hazard&CHEM_TOXIC) && v.gas>0) {
    out->vapour_opacity=static_cast<float>(-expm1(-500*v.gas));
    if (out->vapour_opacity>.001f) out->flags|=CHEM_TOXIC_VAPOUR;
  }
  if (v.surface_h2>1e-10) {
    out->flags|=CHEM_SURFACE_BUBBLES;
    if (!v.sealed && v.shape==CHEM_SHAPE_NARROW) out->flags|=CHEM_NARROW_WARNING;
  }
  if (!v.blind && v.aqueous>0 && v.get("H2O")>0) {
    out->sodium_moles=v.get("NaMetal");
    out->potassium_moles=v.get("KMetal");
    out->hydrogen_moles_per_second=v.h2_rate;
  }
  return 1;
}

int32_t chemsim_vessel_set_sealed(ChemLabSim *sim, int32_t vessel_id, int32_t sealed) {
  if (!sim || vessel_id < 0 || (sealed != 0 && sealed != 1)) return 1;
  const auto it = sim->vessels.find(vessel_id);
  if (it == sim->vessels.end()) return 1;
  auto &v = it->second;
  v.sealed = sealed != 0;
  if (!v.sealed) {
    v.sealed_h2_seconds = 0;
    v.outlet_ticks = 0;
  }
  return 0;
}

namespace {
void drawGas(Vessel &source, Vessel &receiver, int method, double dt) {
  // Cover this frame and the next source tick, since the source may tick
  // before the collector. A missed draw then restores pressure monitoring.
  source.outlet_ticks = source.sealed ? 2 : 0;
  source.sealed_h2_seconds = 0;
  auto &trap = receiver.trap;
  const double available = totalGas(source.headspace);
  if (available <= 0) return;

  // The simulated line passes at most 250 mL/s. Draw all components in
  // proportion. Rejected gas and overflow leave the line permanently.
  constexpr double flow_ml_s = 250.;
  const double fraction = min(1., (flow_ml_s / gas_ml_per_mol) * dt / available);
  trap.method = method;
  trap.last_inlet = dominantGas(source.headspace);
  trap.water_absorbed = false;
  trap.wrong_density = false;
  GasAmounts retained{};
  for (size_t i = 0; i < size(gases); ++i) {
    double &pending = source.headspace[i];
    const double moved = pending * fraction;
    if (moved <= 0) continue;
    pending -= moved;
    if (method == CHEM_GAS_WATER_DISPLACEMENT && gases[i].absorbed)
      trap.water_absorbed = true;
    else if ((method == CHEM_GAS_UPWARD_AIR && gases[i].mass <= 29.) ||
             (method == CHEM_GAS_DOWNWARD_AIR && gases[i].mass >= 29.))
      trap.wrong_density = true;
    else
      retained[i] = moved;
  }
  const double incoming = totalGas(retained);
  const double room = gasCapacityMl(receiver) / gas_ml_per_mol - totalGas(trap.moles);
  if (incoming > 0 && room > 0) {
    const double fit = min(1., room / incoming);
    for (size_t i = 0; i < size(gases); ++i) trap.moles[i] += retained[i] * fit;
  }

  // Other emissions (NO, SO2, H2S) remain on the legacy toxic plume path.
  const double other = max(0., source.gas - available);
  source.gas = totalGas(source.headspace) + (other > 1e-10 ? other : 0.);
  source.hazard = gasHazards(source.headspace) | (other > 1e-10 ? CHEM_TOXIC : 0);
  if (!source.gas) source.plume = {};
  source.surface_h2 *= 1. - fraction;
}

ChemGasTrapState trapState(const Vessel &source, const Vessel &receiver) {
  const auto &trap = receiver.trap;
  ChemGasTrapState state{};
  state.sealed = source.sealed;
  state.method = trap.method;
  state.water_absorbed = trap.water_absorbed;
  state.wrong_density = trap.wrong_density;
  state.capacity_ml = gasCapacityMl(receiver);
  state.collected_moles = totalGas(trap.moles);
  state.collected_ml = min(state.capacity_ml, state.collected_moles * gas_ml_per_mol);
  const size_t i = state.collected_moles > 0 ? dominantGas(trap.moles) : trap.last_inlet;
  if (i < size(gases)) {
    const auto &gas = gases[i];
    gas.formula.copy(state.gas_formula, sizeof(state.gas_formula) - 1);
    state.molar_mass = gas.mass;
    copy(gas.rgb.begin(), gas.rgb.end(), state.gas_rgb);
    if (state.collected_moles > 0)
      state.purity = static_cast<float>(trap.moles[i] / state.collected_moles);
  }
  return state;
}
} // namespace

int32_t chemsim_gas_collect_step(ChemLabSim *sim, int32_t source_id, int32_t trap_id,
                                int32_t method, double dt_seconds, ChemGasTrapState *out_state) {
  if (!sim || !out_state || source_id < 0 || trap_id < 0 || source_id == trap_id ||
      !isfinite(dt_seconds) || dt_seconds < 0 || method < CHEM_GAS_NONE ||
      method > CHEM_GAS_DOWNWARD_AIR || (dt_seconds > 0 && method == CHEM_GAS_NONE))
    return 1;
  const auto source = sim->vessels.find(source_id), receiver = sim->vessels.find(trap_id);
  if (source == sim->vessels.end() || receiver == sim->vessels.end()) return 1;
  if (dt_seconds > 0) drawGas(source->second, receiver->second, method, dt_seconds);
  *out_state = trapState(source->second, receiver->second);
  return 0;
}

int32_t chemsim_gas_test_splint(const ChemLabSim *sim, int32_t trap_id, int32_t glowing,
                               int32_t *out_result) {
  if (!sim || !out_result || trap_id < 0 || (glowing != 0 && glowing != 1)) return 1;
  const auto it = sim->vessels.find(trap_id);
  if (it == sim->vessels.end()) return 1;
  const auto &amounts = it->second.trap.moles;
  const size_t i = dominantGas(amounts);
  auto result = i < size(gases) ? gases[i].splint : CHEM_SPLINT_NONE;
  if (gasHazards(amounts) & CHEM_TOXIC) result = CHEM_SPLINT_TOXIC_CLOUD;
  if (result == CHEM_SPLINT_RELIGHT && !glowing) result = CHEM_SPLINT_NONE;
  *out_result = result;
  return 0;
}
