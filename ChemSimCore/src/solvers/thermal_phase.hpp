#pragma once
#include "state/vessel_state.hpp"

namespace chem {
double organicVolume(const Vessel&);
double liquidVolume(const Vessel&);
bool fitsLiquid(const Vessel&);
void dissolveDry(const ChemLabSim&,Vessel&,double dt,double stir);
void dose(const ChemLabSim&,Vessel&,std::string,double amount,bool volume);
void boil(Vessel&);
Vessel emptyVessel(const ChemLabSim&,int id);
} // namespace chem
