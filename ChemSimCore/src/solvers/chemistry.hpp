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
  void precipitate(const Mineral& m);
  void run(double dt);
  void amphoteric();
  void redox();
  void analytical(double dt);
  void phosphate(const char* metal,const char* solid,int ratio,double ksp);
  void organic(double dt);
};
} // namespace chem
