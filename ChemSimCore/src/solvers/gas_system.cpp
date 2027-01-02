#include "solvers/gas_system.hpp"
#include "solvers/equilibrium_solver.hpp"
#include <cmath>
#include <numeric>

using namespace std;
namespace chem {
double henryTransfer(const Species& sp,double kelvin,double liquid_l,double head_l,
                     double dissolved,double gas,double seconds,double stir) {
  if (!(seconds>0 && liquid_l>0 && head_l>0 && sp.henry_cp>0)) return 0;
  // Sander (2023) H_s^cp in mol m^-3 Pa^-1. The dimensionless partition
  // ratio C_l/C_g = H_s^cp RT follows from the ideal gas equation.
  const double T=clamp(kelvin,150.,800.);
  const double H=sp.henry_cp*exp(clamp(sp.henry_temp*(1/T-1/298.15),-30.,30.));
  const double partition=H*8.314462618*T;
  const double ratio=partition*liquid_l/head_l;
  const double kL=.12*(1+3*stir), kG=60.*(1+stir);
  const double kLa=1./(1./kL+partition/kG);
  const double equilibrium=(dissolved-ratio*gas)/(1+ratio);
  return clamp(equilibrium*(-expm1(-kLa*(1+ratio)*seconds)),
               min(0.,equilibrium),max(0.,equilibrium));
}
void exchangeGases(Vessel& v,double seconds,double stir) {
  if (!(seconds>0 && v.aqueous>0)) return;
  const auto& reg=v.mol.registry();
  const double head=max(.001,gasCapacityMl(v)*.001-v.aqueous);
  // Preserve cumulative yields in mol. Dissolved and headspace fractions
  // are partitions of those yields, not new molecules in the assay.
  constexpr string_view names[]={"CO2","SO2","H2S"};
  for (size_t i=0;i<size(names);++i) {
    auto& gas=i==0?v.headspace[3]:v.untrapped_gas[i];
    auto& dissolved=v.dissolved_gas[i];
    if (!(gas>0 || dissolved>0)) continue;
    const double dn=henryTransfer(reg[reg.require(names[i])],v.temp+273.15,v.aqueous,
                                   head,dissolved,gas,seconds,stir);
    gas=max(0.,gas+dn);
    dissolved=max(0.,dissolved-dn);
    v.gas=max(0.,v.gas+dn);
    if (i && gas>1e-10) v.hazard|=CHEM_TOXIC;
  }
  auto& head_n=v.headspace[1];
  if (head_n>0 || (v.get("N")>0 && (v.temp>40 || v.get("OH")>1e-8 || v.sealed || stir>0))) {
    const auto n=reg.require("N"), gas=reg.require("NH3gas");
    const double free=min(max(0.,v.get(n)-v.get("boundN")),speciatedMolarity(v,n)*v.aqueous);
    const double dn=henryTransfer(reg[gas],v.temp+273.15,v.aqueous,head,free,head_n,seconds,stir);
    if (abs(dn)<1e-15) return;
    v.mol[n]-=dn;
    v.mol[gas]+=dn;
    head_n+=dn;
    v.gas=max(0.,v.gas+dn);
    v.temp-=23000*dn/v.capacity;
    if (dn>0) {
      v.hazard|=CHEM_TOXIC;
      v.record("NH3(aq) -> NH3(g)");
      if (v.plume==RGB{}) v.plume={1,1,1};
    }
  }
}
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
} // namespace chem
