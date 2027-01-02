#pragma once
#include "state/vessel_state.hpp"

namespace chem {
void prepareSample(const ChemLabSim&,Vessel&,const Contract&);
std::string ionKey(std::string_view input);
bool identify(const std::vector<std::string>&,const char*,ChemEndlessGrade&);
} // namespace chem
