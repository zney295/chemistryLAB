#pragma once
#include "state/vessel_state.hpp"
#include "catalog/minerals.hpp"

namespace chem {
struct Chemistry {
  Vessel &v;
  double &n(const char *id) { return v.mol[id]; }
  void emit(double x, int flags, RGB rgb = white);
  void run(double dt);
  void partitionIodine(double previous, double extracted);
};
} // namespace chem
