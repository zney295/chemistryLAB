#pragma once
#include "solvers/thermal_phase.hpp"
#include "solvers/equilibrium_solver.hpp"
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace chem {
template <typename F> int mutate(ChemLabSim *sim, int id, F action) try {
  if (!sim || id < 0)
    return 0;
  auto &original = sim->vessels.at(id);
  Vessel next = original;
  action(next);
  if (!std::isfinite(next.temp) || next.temp <= -273.15 || next.aqueous < 0)
    return 0;
  // Newly supplied heat can replenish suspended droplets. High residual
  // temperature alone must not defeat ventilation after a transient reaction.
  if (next.aqueous <= 0 || next.temp <= 92)
    next.mist = 0;
  else if (next.temp > original.temp)
    next.mist = 1;
  if (next.shape && next.aqueous>0) {
    next.thermal_load+=std::abs(next.temp-original.temp);
    if (next.thermal_load>=85.) next.fracture|=CHEM_THERMAL_BREAK;
  }
  boil(next);
  if (!fitsLiquid(next) || !equilibrate(next).converged) return 0;
  for (auto key:next.mol.ids())
    if (!std::isfinite(next.get(key)) || next.get(key)<-1e-12) return 0;
  next.mol.compact();
  original = std::move(next);
  return 1;
} catch (...) {
  return 0;
}
inline bool valid(double x) { return std::isfinite(x) && x >= 0 && x <= 1e9; }
inline int writeText(const std::string &text, char *buf, size_t size) {
  if (!buf || !size)
    return 1;
  if (size <= text.size()) {
    *buf = 0;
    return 1;
  }
  std::memcpy(buf, text.c_str(), text.size() + 1);
  return 0;
}
void recordDrop(Vessel&,double ml);
} // namespace chem
