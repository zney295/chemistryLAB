#include "api/api_support.hpp"
#include "solvers/chemistry.hpp"
#include "solvers/acid_base.hpp"
#include "solvers/gas_system.hpp"
#include "optics/spectroscopy.hpp"

using namespace std;
using namespace chem;
ChemLabSim *chemsim_create_from_memory(const char *reagents,const char *contracts) try {
  auto data=catalogFromMemory(reagents,contracts);
  return data ? new ChemLabSim(std::move(data)) : nullptr;
} catch (...) { return nullptr; }
ChemLabSim *chemsim_create(const char *dir) try {
  auto data=catalogFromDirectory(dir);
  return data ? new ChemLabSim(std::move(data)) : nullptr;
} catch (...) { return nullptr; }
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
           exchangeGases(v,dt,stir);
           v.h2_rate=0;
           v.thermal_load*=exp(-dt*1.8);
           v.surface_h2*=gas_retention;
           if (v.surface_h2<1e-10) v.surface_h2=0;
           if (v.surface_h2<1e-6) v.narrow_seconds=0;
           v.foam *= retention;
           v.gas *= gas_retention;
           for (double &amount : v.headspace) amount *= gas_retention;
           for (double &amount : v.untrapped_gas) amount *= gas_retention;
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
