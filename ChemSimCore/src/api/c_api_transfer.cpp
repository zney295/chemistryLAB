#include "api/api_support.hpp"
#include "solvers/chemistry.hpp"
#include "solvers/gas_system.hpp"

using namespace std;
using namespace chem;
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
  for (auto [key,n] : a.mol) {
    if (find(begin(dissolved), end(dissolved), key) == end(dissolved)) continue;
    double moved = n * fraction;
    b.mol[key] += moved;
    a.mol.at(key) -= moved;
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
  ChemLabSim work(receiver->registry);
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
