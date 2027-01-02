#include "solvers/chemistry.hpp"
#include "organic/organic_rewriter.hpp"
#include "solvers/condition_kinetics.hpp"
#include "solvers/gas_system.hpp"
#include "solvers/acid_base.hpp"
#include "solvers/equilibrium_solver.hpp"
#include "solvers/redox_engine.hpp"
#include <cmath>
#include <stdexcept>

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
    if (k > 0 && string_view(key)=="SO2") v.untrapped_gas[1]+=k*x;
    if (k > 0 && string_view(key)=="H2S") v.untrapped_gas[2]+=k*x;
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
void Chemistry::run(double dt) {
  if(!v.aqueous) runSpecials(v,Stage::dry,dt);
  if (v.aqueous <= 0) {
    organic::reactOrganic(v,dt);
    return;
  }
  runSpecials(v,Stage::hydration,dt);
  react("Ca(OH)2 -> Ca2+ + 2OH-", {{"portlandite", -1}, {"Ca", 1}, {"OH", 2}},
        0, .021 * v.aqueous + v.get("H") / 2 - v.get("OH") / 2);
  double neutralized=runSpecials(v,Stage::neutralization,dt);
  react("NH3 + H+ -> NH4+", {{"H", -1}, {"boundN", 1}}, 51500,
        v.get("N") - v.get("boundN"));
  react("CH3COOH + OH- -> CH3COO- + H2O",
        {{"OH", -1}, {"boundAc", 1}, {"H2O", 1}}, 55200,
        v.get("Ac") - v.get("boundAc"));
  react("CH3COO- + H+ -> CH3COOH", {{"boundAc", -1}, {"H", -1}}, 2000);
  react("NH4+ + OH- -> NH3 + H2O", {{"boundN", -1}, {"OH", -1}, {"H2O", 1}},
        5800);
  if (v.aqueous) {
    emit(react("CaCO3 + 2CH3COOH -> Ca2+ + 2CH3COO- + CO2 + H2O",
         {{"calcite",-1},{"Ca",1},{"boundAc",2},{"CO2",1},{"H2O",1}},0,
         (v.get("Ac")-v.get("boundAc"))*.5),0);
    emit(react("Cu2(OH)2CO3 + 4H+ -> 2Cu2+ + CO2 + 3H2O",
         {{"malachite",-1},{"H",-4},{"Cu",2},{"CO2",1},{"H2O",3}}),0);
    emit(react("Cu2(OH)2CO3 + 4CH3COOH -> 2Cu2+ + 4CH3COO- + CO2 + 3H2O",
         {{"malachite",-1},{"Cu",2},{"boundAc",4},{"CO2",1},{"H2O",3}},0,
         (v.get("Ac")-v.get("boundAc"))*.25),0);
    runSpecials(v,Stage::dissolution,dt);
    // Saturable adsorption. Track bound iodine separately from dissolved I2.
    react("I2(aq) -> I2(ads)",{{"I2",-1},{"adsI",1}},0,v.get("charcoal")*.025-v.get("adsI"));
  }

  emit(react("CaCO3 + 2H+ -> Ca2+ + CO2 + H2O",
             {{"calcite", -1}, {"H", -2}, {"Ca", 1}, {"CO2", 1}, {"H2O", 1}},
             15300),
       0);
  emit(react("CO3(2-) + 2H+ -> CO2 + H2O",
             {{"C", -1}, {"H", -2}, {"CO2", 1}, {"H2O", 1}}),
       0);
  emit(react("S2- + 2H+ -> H2S", {{"S", -1}, {"H", -2}, {"H2S", 1}}),
       CHEM_TOXIC);
  // Bound iodine is exchangeable. Redox sees one common pool, then
  // starch binding and partitioning restore the measured phases.
  const double bound=v.get("starchI"), extracted=v.get("Iorg");
  if (bound || extracted) {
    n("I2")+=bound+extracted;
    n("starch")+=bound;
    n("starchI")=n("Iorg")=0;
  }
  analytical();
  organic::reactOrganic(v,dt);
  organic();
  if (!equilibrate(v).converged) throw runtime_error("aqueous equilibrium failed");
  runRedox(v,dt);
  partitionIodine(bound,extracted);
  if (v.get("H")) {
    emit(react("S2O3(2-) + 2H+ -> S(s) + SO2 + H2O",
         {{"thio",-1},{"H",-2},{"sulfur",1},{"SO2",1},{"H2O",1}}),CHEM_TOXIC);
    emit(react("SO3(2-) + 2H+ -> SO2 + H2O",
         {{"sulfite",-1},{"H",-2},{"SO2",1},{"H2O",1}}),CHEM_TOXIC);
  }
  runSpecials(v,Stage::peroxide,dt);
  if (!equilibrate(v).converged) throw runtime_error("product equilibrium failed");
  runSpecials(v,Stage::dry,dt);
  if (v.get("mirror") > 0)
    v.milestones |= CHEM_SILVER_MIRROR;
  if (neutralized > 0) {
    const double ph = -log10(hydrogen(v));
    if (ph >= 6.9 && ph <= 7.1)
      v.milestones |= CHEM_PRECISE_NEUTRALIZATION;
  }
}

void Chemistry::organic() {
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
  // The diamminesilver reservoir participates in the same analytical
  // silver and ligand budgets as uncomplexed Ag+.
  if (v.get("AgN2") && (v.get("glucose") || v.get("fructose") || v.get("aldehyde"))) {
    n("Ag")+=v.get("AgN2");
    n("N")+=2*v.get("AgN2");
    n("AgN2")=0;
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
