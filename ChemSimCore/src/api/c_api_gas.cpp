#include "solvers/gas_system.hpp"
#include <cmath>

using namespace std;
using namespace chem;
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
