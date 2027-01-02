#pragma once
#include "state/vessel_state.hpp"
#include <cmath>

namespace chem {
struct Balance {
  double charge = 0, strength = 0;
  void ion(double c, int z) {
    charge += c * z;
    strength += .5 * c * z * z;
  }
};
struct Distribution {
  double ln_partition = 0, mean = 0, variance = 0;
  double z2(int z) const { return (z + mean) * (z + mean) + variance; }
};
double kw(double temp);
double logGammaUnit(double strength);
Distribution distribution(const Species &, double ln_h_activity, double ln_gamma);
Balance balance(const Vessel &, double h);
double hydrogen(const Vessel &);

// Brent–Dekker in pH space. Safeguard the rational interpolation with a
// bracketed step when plateaus or vanishing denominators defeat the secant.
template <class Charge> double brentPH(Charge charge) {
  double a = -2, b = 16, fa = charge(a), fb = charge(b);
  if (fa <= 0)
    return a;
  if (fb >= 0)
    return b;
  if (std::abs(fa) < std::abs(fb)) {
    std::swap(a, b);
    std::swap(fa, fb);
  }
  double c = a, fc = fa, d = c;
  bool bisected = true;
  for (int i = 0; i < 90; ++i) {
    if (std::abs(b - a) < 1e-12 || fb == 0)
      break;
    double s = b - fb * (b - a) / (fb - fa);
    if (fa != fc && fb != fc)
      s = a * fb * fc / ((fa - fb) * (fa - fc)) + b * fa * fc / ((fb - fa) * (fb - fc)) +
          c * fa * fb / ((fc - fa) * (fc - fb));
    const double bound = (3 * a + b) * .25;
    const double width = std::abs(bisected ? b - c : c - d);
    bisected =
        !(s > std::min(bound, b) && s < std::max(bound, b)) || std::abs(s - b) >= .5 * width || width < 1e-12;
    if (bisected)
      s = .5 * (a + b);
    const double fs = charge(s);
    d = c;
    c = b;
    fc = fb;
    if ((fs > 0) == (fa > 0)) {
      a = s;
      fa = fs;
    } else {
      b = s;
      fb = fs;
    }
    if (std::abs(fa) < std::abs(fb)) {
      std::swap(a, b);
      std::swap(fa, fb);
    }
  }
  return b;
}
} // namespace chem
