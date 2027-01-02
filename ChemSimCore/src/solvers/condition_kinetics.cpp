#include "solvers/condition_kinetics.hpp"
#include "solvers/acid_base.hpp"
#include "solvers/chemistry.hpp"
#include "solvers/gas_system.hpp"
#include <cmath>
#include <stdexcept>

using namespace std;
namespace chem {
Conditions conditions(const Vessel &v, bool include_ph) {
  Conditions c;
  c.temp_c = v.temp;
  c.pressure_atm = v.pressure_atm;
  c.apparatus = v.apparatus_mode;
  c.inert_atmosphere = v.atmosphere == nitrogen || v.atmosphere == argon;
  c.uv_light = v.uv_light;
  c.anhydrous = v.get("H2O") <= 1e-10;
  if (include_ph && v.aqueous > 0)
    c.ph = -log10(max(hydrogen(v), 1e-30));
  double amounts[5]{}, total = 0;
  for (auto id : v.mol.ids()) {
    const unsigned category = v.mol.registry()[id].fluid.solvent_class;
    if (category) {
      amounts[category] += v.get(id);
      total += v.get(id);
    }
  }
  for (unsigned bit : {polar_protic, polar_aprotic, nonpolar})
    if (amounts[bit] > 1e-12 && amounts[bit] >= .05 * total)
      c.solvents |= bit;
  return c;
}
bool ConditionRule::matches(const Conditions &c, const Vessel &v, double amount) const {
  if (!temp_c.contains(c.temp_c) || !pressure_atm.contains(c.pressure_atm) || !ph.contains(c.ph) ||
      (solvent_classes && !(solvent_classes & c.solvents)) ||
      (apparatus_modes && !(apparatus_modes & (1u << c.apparatus))) ||
      (anhydrous && *anhydrous != c.anhydrous) ||
      (inert_atmosphere && *inert_atmosphere != c.inert_atmosphere) || (uv_light && *uv_light != c.uv_light))
    return false;
  if (!any_present.empty() &&
      none_of(any_present.begin(), any_present.end(), [&](SpeciesId id) { return v.get(id) > 0; }))
    return false;
  for (auto id : catalysts_required)
    if (v.get(id) <= 1e-12)
      return false;
  for (auto [id, min] : min_molar)
    if (v.aqueous <= 0 || v.get(id) < min * v.aqueous)
      return false;
  for (auto [id, min] : min_eq)
    if (v.get(id) + 1e-15 < min * amount)
      return false;
  return true;
}
double ExtentBound::available(const Vessel &v) const {
  double total = molar * v.aqueous;
  for (const auto &[id, weight] : weights)
    total += weight * v.get(id);
  return max(0., total / divisor);
}
double ConditionRule::catalystShift(const Vessel &v) const {
  double sum = 0;
  for (auto [id, shift] : catalysts_optional)
    if (v.get(id) > 1e-12)
      sum += shift;
  return sum;
}
double Arrhenius::rate(double temp_c, double delta, double steric, double electronic,
                       double condition) const {
  if (!(temp_c > -273.15) || !(A > 0) || !(steric > 0) || !(electronic > 0) || !(condition > 0))
    return 0;
  constexpr double R = 8.31446261815324;
  const double exponent =
      log(A) - (Ea + delta) / (R * (temp_c + 273.15)) + log(steric) + log(electronic) + log(condition);
  return exp(clamp(exponent, -700., 60.));
}
double Pathway::rate(const Conditions &c, const Vessel &v, double available, RateFactors factors) const {
  if (available <= 1e-16 || !when.matches(c, v, available))
    return 0;
  const double shift = factors.substrate_shift + factors.solvent_shift + when.catalystShift(v);
  return kinetics.rate(c.temp_c, shift, factors.steric, factors.electronic, factors.condition);
}
double competitiveExtent(double available, double rate, double total_rate, double seconds) {
  if (!(available > 0 && rate > 0 && total_rate > 0 && seconds > 0))
    return 0;
  // Backward Euler on a first-order pool. Divide through by dt to avoid
  // overflow at large time steps and conserve the finite substrate budget.
  return available * (min(rate, total_rate) / (1 / seconds + total_rate));
}
namespace {
struct Proposal {
  const Pathway *rule;
  double amount, rate, extent = 0;
  SpeciesId limiting;
};
double apply(Vessel &v, const Pathway &path, double extent) {
  if (extent <= 1e-16)
    return 0;
  for (auto [id, k] : path.terms) {
    const auto &s = v.mol.registry()[id];
    v.mol[id] = max(0., v.get(id) + k * extent);
    if (k <= 0)
      continue;
    if (s.name == "H2O" && !v.aqueous)
      v.aqueous = k * extent * .018015;
    if (s.phase == Phase::gas) {
      if (s.name == "SO2")
        v.untrapped_gas[1] += k * extent;
      if (s.name == "H2S")
        v.untrapped_gas[2] += k * extent;
      for (size_t i = 0; i < size(gases); ++i)
        if (s.name == gases[i].product)
          v.headspace[i] += k * extent;
      Chemistry{v}.emit(k * extent, path.hazard);
    }
  }
  if (path.foam) {
    v.foam += extent;
    v.milestones |= CHEM_IODIDE_FOAM;
  }
  v.hazard |= path.hazard;
  v.temp += extent * path.heat / v.capacity;
  if (!path.equation.empty())
    v.record(path.equation);
  return extent;
}
double compete(Vessel &v, span<const Pathway> group, double dt) {
  vector<Proposal> paths;
  optional<Conditions> current;
  bool has_ph = false;
  for (const auto &path : group) {
    if (!path.immediate && dt <= 0)
      continue;
    double available = 1e30;
    SpeciesId limiting = no_species;
    for (auto [id, k] : path.terms)
      if (k < 0) {
        const double n = v.get(id) / -k;
        if (n < available) {
          available = n;
          limiting = id;
        }
        if (n <= 1e-16)
          break;
      }
    if (available <= 1e-16 || limiting == no_species)
      continue;
    for (const auto &bound : path.bounds)
      available = min(available, bound.available(v));
    if (available <= 1e-16)
      continue;
    const bool need_ph = path.when.ph.min > -1e30 || path.when.ph.max < 1e30;
    if (!current || (need_ph && !has_ph)) {
      current = conditions(v, need_ph);
      has_ph = need_ph;
    }
    if (double k = path.rate(*current, v, available); k > 0) {
      if (group.size() == 1)
        return apply(v, path, path.immediate ? available : competitiveExtent(available, k, k, dt));
      paths.push_back({&path, available, k, 0, limiting});
    }
  }
  double reacted = 0;
  for (auto &p : paths) {
    int highest = p.rule->priority;
    double total = 0;
    for (const auto &q : paths)
      if (p.limiting == q.limiting) {
        highest = max(highest, q.rule->priority);
        if (q.rule->priority == p.rule->priority)
          total += q.rate;
      }
    if (highest == p.rule->priority)
      p.extent =
          p.rule->immediate ? p.amount * p.rate / total : competitiveExtent(p.amount, p.rate, total, dt);
  }
  // A nonlimiting reagent can also be shared between different pools.
  vector<double> allocation;
  for (const auto &p : paths) {
    double fraction = 1;
    for (auto [id, k] : p.rule->terms)
      if (k < 0) {
        double demand = 0;
        for (const auto &q : paths)
          for (auto [other, coeff] : q.rule->terms)
            if (id == other && coeff < 0)
              demand -= q.extent * coeff;
        if (demand > 0)
          fraction = min(fraction, v.get(id) / demand);
      }
    allocation.push_back(p.extent * fraction);
  }
  for (size_t i = 0; i < paths.size(); ++i)
    reacted += apply(v, *paths[i].rule, allocation[i]);
  return reacted;
}
} // namespace

double runSpecials(Vessel &v, Stage stage, double dt) {
  auto paths = v.data().pathways(stage);
  double reacted = 0;
  while (!paths.empty()) {
    size_t length = 1;
    while (length < paths.size() && paths[length].sequence == paths[0].sequence)
      ++length;
    reacted += compete(v, paths.first(length), dt);
    paths = paths.subspan(length);
  }
  return reacted;
}
} // namespace chem
