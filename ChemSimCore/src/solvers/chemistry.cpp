#include "solvers/chemistry.hpp"
#include "solvers/gas_system.hpp"
#include "solvers/acid_base.hpp"
#include <cmath>

using namespace std;
namespace chem {
double Chemistry::react(const char *eq, initializer_list<Term> terms, double heat,
             double limit) {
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
void Chemistry::emit(double x, int flags, RGB rgb) {
  if (x <= 0)
    return;
  v.gas += x;
  v.hazard |= flags;
  if (rgb != white || v.plume == RGB{})
    v.plume = rgb;
}
void Chemistry::precipitate(const Mineral &m) {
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
void Chemistry::run(double dt) {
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

void Chemistry::amphoteric() {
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
void Chemistry::redox() {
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
void Chemistry::organic(double dt) {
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
} // namespace chem
