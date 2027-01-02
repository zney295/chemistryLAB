#pragma once
#include "state/vessel_state.hpp"

namespace chem {
struct Balance {
  double charge = 0, strength = 0;
  void ion(double c, int z) {
    charge += c * z;
    strength += .5 * c * z * z;
  }
};
double kw(double temp);
Balance balance(const Vessel&,double h);
double hydrogen(const Vessel&);
} // namespace chem
