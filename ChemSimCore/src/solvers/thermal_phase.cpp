#include "solvers/thermal_phase.hpp"
#include "solvers/chemistry.hpp"
#include "solvers/separation.hpp"
#include "solvers/gas_system.hpp"
#include <cmath>
#include <stdexcept>

using namespace std;
namespace chem {
double organicVolume(const Vessel& v) {
  double total=0;
  for(auto id:v.mol.ids()) {
    const auto& s=v.mol.registry()[id];
    if(s.phase==Phase::organic && s.density>0)
      total+=v.get(id)*(s.name=="ester"?.09768:.001*s.mass/s.density);
  }
  return total;
}

void dissolve(Vessel &v, const Reagent &r, double x, bool dry) {
  for (auto key : r.ids) {
    v.mol[key] += x;
    const auto& sp=v.mol.registry()[key];
    if (sp.phase==Phase::gas) {
      for (size_t i=0;i<size(gases);++i) if (sp.name==gases[i].product) {
        v.headspace[i]+=x;
        v.gas+=x;
        v.hazard|=gases[i].hazards;
        v.plume=gases[i].rgb;
      }
    }
  }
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
  if (v.aqueous <= 0 && organicVolume(v)<=0)
    return;
  for (auto entry = v.dry.begin(); entry != v.dry.end();) {
    const auto &reagent = sim.catalog.at(entry->first);
    if(!v.aqueous && !v.mol.registry()[reagent.ids.front()].soluble_organic) {
      ++entry; continue;
    }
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

void dose(const ChemLabSim &sim, Vessel &v, string id, double amount, bool volume) {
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
  const bool organic = v.mol.registry()[r.ids.front()].phase==Phase::organic;
  if (stock && (solid || organic || key == "H2O"))
    throw invalid_argument("no stock");
  v.capacity += grams * (stock || key == "H2O" ? 4.18 : r.fraction ? 2.5 : .8);
  if (solid || organic) {
    v.mol[key] += x;
    if (organic) dissolveDry(sim,v,0,0);
  }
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
// Atmospheric boiling approximation. Resolve glass stress and endothermic
// reactions first, then spend only excess sensible heat on vaporization.
// A sealed sample retains its condensate. Steam is never a collectible gas.
void boil(Vessel &v) {
  if (v.apparatus_mode!=open && liquidVolume(v)>0) {
    const double bp=bubblePoint(v);
    if(v.temp>bp) {v.temp=bp;v.mist=1;}
    return;
  }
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
Vessel emptyVessel(const ChemLabSim &sim, int id) {
  Vessel next(sim.registry);
  if (auto previous = sim.vessels.find(id); previous != sim.vessels.end()) {
    next.liquid_limit = previous->second.liquid_limit;
    next.gradual_glucose = previous->second.gradual_glucose;
    next.shape = previous->second.shape;
  }
  return next;
}
} // namespace chem
