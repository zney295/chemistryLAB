#pragma once
#include "organic/organic_rewriter.hpp"

namespace chem {
double logDistribution(const organic::Molecule &, double ph, const Species *known = nullptr);
double organicFraction(double logD, double organic_l, double aqueous_l);
bool extractLLE(Vessel &funnel, Vessel &organic_receiver, Vessel &aqueous_receiver);
double vaporPressureAtm(const Fluid &, double temp_c);
double bubblePoint(const Vessel &);
struct Distillation {
  double head_temp_c = 0;
  double distilled_ml = 0;
};
Distillation distillStep(Vessel &pot, Vessel &receiver, double power_watts, double dt_seconds);
} // namespace chem
