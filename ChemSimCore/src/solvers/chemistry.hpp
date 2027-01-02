#pragma once
#include "state/vessel_state.hpp"
#include "catalog/minerals.hpp"
#include <initializer_list>

namespace chem {
struct Term {
  const char *id;
  double coefficient;
};
// Signed stoichiometry. Positive terms are products. Heat is J per mole of
// extent.
struct Chemistry {
  Vessel &v;
  double &n(const char *id) { return v.mol[id]; }
  double react(const char* eq,std::initializer_list<Term> terms,double heat=0,double limit=1e30);
  void emit(double x,int flags,RGB rgb=white);
  void run(double dt);
  void analytical();
  void partitionIodine(double previous,double extracted);
  void organic(double dt);
};
} // namespace chem
