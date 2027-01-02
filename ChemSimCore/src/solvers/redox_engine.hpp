#pragma once
#include "state/vessel_state.hpp"

namespace chem {
void compileRedoxPairs(ChemCatalog &);
double reductionPotential(const Vessel &, const RedoxCouple &, double hydrogen_activity);
bool runRedox(Vessel &, double seconds);
} // namespace chem
