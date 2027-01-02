#include "solvers/acid_base.hpp"
#include "organic/mol_graph.hpp"
#include "solvers/equilibrium_solver.hpp"
#include <numbers>

using namespace std;
namespace chem {
double kw(double temp) {
  return 1e-14 * exp(6710 * (1 / 298.15 - 1 / (clamp(temp, 0., 150.) + 273.15)));
}
double logGammaUnit(double strength) {
  // Extended Debye–Hückel with a finite high-I limit (effective size 4.5 Å).
  const double r = sqrt(max(0., strength));
  return -numbers::ln10 * .509 * r / (1 + 1.476 * r);
}
Distribution distribution(const Species &sp, double ln_h, double g) {
  if (sp.pKa.empty() && !sp.hydrolysis)
    return {};
  const int z = sp.charge - sp.protons;
  const int count = int(sp.pKa.size());
  double weight[10]{}, high = 0;
  for (int i = 1; i <= count; ++i) {
    weight[i] = sp.log_protonation[i] + i * ln_h - g * i * (2 * z + i);
    high = max(high, weight[i]);
  }
  if (sp.hydrolysis) {
    weight[count + 1] = log(sp.hydrolysis) - ln_h + g * (2 * z - 1);
    high = max(high, weight[count + 1]);
  }
  double sum = 0, mean = 0, second = 0;
  for (int i = 0; i <= count + int(sp.hydrolysis > 0); ++i) {
    const double fraction = exp(clamp(weight[i] - high, -700., 30.));
    const int h = i <= count ? i : -1;
    sum += fraction;
    mean += h * fraction;
    second += h * h * fraction;
  }
  mean /= sum;
  return {log(sum) + high, mean, max(0., second / sum - mean * mean)};
}
Balance balance(const Vessel &v, double h) {
  if (!(v.aqueous > 0))
    return {};
  const double g = v.activity == Vessel::Activity::ideal ? 0 : logGammaUnit(v.equilibrium.strength);
  const double lnh = log(h);
  Balance b;
  b.ion(h / exp(g), 1);
  b.ion(kw(v.temp) / (h * exp(g)), -1);
  for (auto id : v.mol.ids()) {
    const auto &sp = v.mol.registry()[id];
    if (sp.phase != Phase::aqueous || sp.name == "H" || sp.name == "OH")
      continue;
    const double c = v.get(id) / v.aqueous;
    if (c == 0)
      continue;
    const auto d = distribution(sp, lnh, g);
    const int z = sp.charge - sp.protons;
    b.charge += (z + d.mean) * c;
    b.strength += .5 * d.z2(z) * c;
  }
  for(const auto& [_,p]:v.products) b.ion(p.moles/v.aqueous,p.molecule->charge);
  // Pooled coordination steps are already represented by their analytical
  // components above. Replace that contribution with the actual complex.
  if (freshSpeciation(v)) {
    const auto &state = v.equilibrium;
    for (const auto &row : v.data().equilibria)
      if (row.pooled) {
        for (int j = 0; j < state.complexes; ++j)
          if (state.secondary[j] == row.product) {
            for (auto [id, k] : row.terms) {
              const auto &sp = v.mol.registry()[id];
              if (sp.name == "OH")
                continue;
              const auto d = distribution(sp, lnh, g);
              const int z = sp.charge - sp.protons;
              b.charge += k * (z + d.mean) * state.molarity[j];
              b.strength += .5 * k * d.z2(z) * state.molarity[j];
            }
          }
      }
  }
  return b;
}
double hydrogen(const Vessel &v) {
  if (freshSpeciation(v))
    return v.equilibrium.h;
  if (!(v.aqueous > 0))
    return 1e-7;
  const double ph = brentPH([&](double p) { return balance(v, exp(-numbers::ln10 * p)).charge; });
  return exp(-numbers::ln10 * ph);
}
} // namespace chem
