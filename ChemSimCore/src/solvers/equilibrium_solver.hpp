#pragma once
#include "state/vessel_state.hpp"

namespace chem {
struct EquilibriumResult {
  bool converged = false, active_set = false, warm = false;
  int iterations = 0;
  double max_residual = 0, saturation_error = 0;
};
bool freshSpeciation(const Vessel &);
double speciatedMolarity(const Vessel &, SpeciesId);
double activity(const Vessel &, SpeciesId, double hydrogen_activity);
EquilibriumResult equilibrate(Vessel &, bool force_active_set = false);
} // namespace chem
