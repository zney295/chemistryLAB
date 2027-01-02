#include "solvers/redox_engine.hpp"
#include "solvers/acid_base.hpp"
#include "solvers/equilibrium_solver.hpp"
#include "solvers/gas_system.hpp"
#include <cmath>
#include <numbers>
#include <numeric>
#include <stdexcept>

using namespace std;
namespace chem {
namespace {
constexpr double R = 8.314462618, F = 96485.33212, presence = 1e-10;
constexpr size_t max_couples = 64;
bool permits(const RedoxCouple &a, const RedoxCouple &b) {
  return a.partners.empty() || find(a.partners.begin(), a.partners.end(), b.id) != a.partners.end();
}
string netEquation(const SpeciesRegistry &reg, const vector<Component> &terms) {
  string left, right;
  for (auto [id, k] : terms) {
    const auto &s = reg[id];
    auto &side = k < 0 ? left : right;
    if (!side.empty())
      side += " + ";
    if (abs(k) > 1)
      side += to_string(abs(k));
    if (s.phase == Phase::solid)
      side += s.formula;
    else if (s.label.find(" / ") == string::npos)
      side += s.label;
    else {
      side += s.formula;
      if (abs(s.charge) > 1)
        side += "(" + to_string(abs(s.charge)) + (s.charge < 0 ? "-)" : "+)");
      else if (s.charge)
        side += s.charge < 0 ? "-" : "+";
    }
  }
  return left + " -> " + right;
}
double available(const Vessel &v, SpeciesId id) {
  const auto &sp = v.mol.registry()[id];
  if (sp.phase == Phase::gas) {
    for (size_t i = 0; i < size(gases); ++i)
      if (gases[i].product == sp.name)
        return min(v.get(id), v.headspace[i]);
  }
  return v.get(id);
}
bool matches(const Vessel &v, const KineticModifier &m) {
  if (v.temp < m.min_temp || v.temp > m.max_temp)
    return false;
  for (auto [id, c] : m.min_molar)
    if (v.get(id) < v.aqueous * c)
      return false;
  for (auto [id, c] : m.max_molar)
    if (v.get(id) > v.aqueous * c)
      return false;
  return true;
}
bool allowed(Vessel &v, const RedoxCouple &a, const RedoxCouple &b, double &scale) {
  using Action = KineticModifier::Action;
  for (const auto &m : a.modifiers) {
    if (!m.partner.empty() && b.id != m.partner)
      continue;
    const bool yes = matches(v, m);
    if (m.action == Action::select && !yes)
      return false;
    if (!yes)
      continue;
    if (m.action == Action::scale) {
      scale *= m.scale;
      continue;
    }
    if (m.action == Action::passivate) {
      auto &film = v.passivation;
      if (find(film.begin(), film.end(), a.reductant) == film.end())
        film.push_back(a.reductant);
    }
    if (m.action == Action::passivate || m.action == Action::inhibit)
      return false;
  }
  return true;
}
void emitProduct(Vessel &v, const Species &sp, double amount) {
  if (sp.phase != Phase::gas)
    return;
  for (size_t i = 0; i < size(gases); ++i)
    if (gases[i].product == sp.name) {
      v.headspace[i] = max(0., v.headspace[i] + amount);
      if (amount > 0)
        v.hazard |= gases[i].hazards;
    }
  v.gas = max(0., v.gas + amount);
  if (amount <= 0)
    return;
  if (sp.name == "NO" || sp.name == "NO2") {
    v.hazard |= CHEM_TOXIC;
    v.plume = {.68f, .22f, .055f};
  } else if (sp.name == "Cl2")
    v.plume = {.72f, .83f, .13f};
  else if (sp.name == "SO2" || sp.name == "H2S") {
    v.hazard |= CHEM_TOXIC;
    v.untrapped_gas[sp.name == "SO2" ? 1 : 2] += amount;
  } else if (v.plume == RGB{})
    v.plume = {1, 1, 1};
}
} // namespace

void compileRedoxPairs(ChemCatalog &data) {
  const auto &reg = data.species;
  const auto &table = data.redox;
  if (table.size() > max_couples)
    throw length_error("redox table");
  auto known = [&](const string &id) {
    if (none_of(table.begin(), table.end(), [&](const auto &row) { return row.id == id; }))
      throw invalid_argument("unknown redox couple " + id);
  };
  for (const auto &a : table) {
    for (const auto &p : a.partners)
      known(p);
    for (const auto &m : a.modifiers)
      if (!m.partner.empty())
        known(m.partner);
    if (none_of(a.terms.begin(), a.terms.end(),
                [&](auto t) { return t.id == a.oxidant && t.coefficient < 0; }) ||
        none_of(a.terms.begin(), a.terms.end(),
                [&](auto t) { return t.id == a.reductant && t.coefficient > 0; }))
      throw invalid_argument("invalid half-reaction orientation " + a.id);
  }
  for (size_t i = 0; i < table.size(); ++i)
    for (size_t j = 0; j < table.size(); ++j) {
      const auto &a = table[i];
      const auto &b = table[j];
      if (i == j || !a.reduction || !b.oxidation || !permits(a, b) || !permits(b, a))
        continue;
      RedoxPair pair;
      pair.acceptor = i;
      pair.donor = j;
      pair.id = a.id + "/" + b.id;
      pair.electrons = lcm(a.electrons, b.electrons);
      map<SpeciesId, int> net;
      for (auto [id, k] : a.terms)
        net[id] += k * (pair.electrons / a.electrons);
      for (auto [id, k] : b.terms)
        net[id] -= k * (pair.electrons / b.electrons);
      // The current collector and the plated form need not share a visual ID.
      if (a.deposit != no_species && net[a.reductant] > 0) {
        net[a.deposit] += net[a.reductant];
        net[a.reductant] = 0;
      }
      if (net[a.oxidant] >= 0 || net[b.reductant] >= 0)
        continue;
      for (auto [id, k] : net)
        if (k) {
          pair.terms.push_back({id, k});
          pair.heat -= 1000 * k * reg[id].dHf_298;
        }
      reg.validate(pair.id, pair.terms);
      const auto eq = a.equations.find(b.id);
      pair.equation = eq == a.equations.end() ? netEquation(reg, pair.terms) : eq->second;
      data.pairs.push_back(std::move(pair));
    }
}
double reductionPotential(const Vessel &v, const RedoxCouple &half, double h) {
  const double T = clamp(v.temp + 273.15, 1., 2000.);
  double lnQ = 0;
  for (auto [id, k] : half.terms) {
    const double a =
        v.mol.registry()[id].phase == Phase::gas
            ? available(v, id) * R * T / (101325. * max(.000001, gasCapacityMl(v) * 1e-6 - v.aqueous * .001))
            : activity(v, id, h);
    lnQ += k * log(max(1e-7, a));
  }
  return half.E0_298 + half.dE0_dT * (T - 298.15) - (R * T / (half.electrons * F)) * lnQ;
}

bool runRedox(Vessel &v, double seconds) {
  if (v.aqueous <= 0)
    return false;
  const auto &data = v.data();
  const auto &table = data.redox;
  v.passivation.clear();
  array<bool, max_couples> accepts{}, donates{}, known{};
  bool any_acceptor = false, any_donor = false;
  for (size_t i = 0; i < table.size(); ++i) {
    const auto &half = table[i];
    accepts[i] = half.reduction && available(v, half.oxidant) > presence;
    donates[i] = half.oxidation && available(v, half.reductant) > presence;
    any_acceptor |= accepts[i];
    any_donor |= donates[i];
  }
  if (!any_acceptor || !any_donor)
    return false;
  const double T = clamp(v.temp + 273.15, 1., 2000.);
  const double h = hydrogen(v);
  array<double, max_couples> potentials{};
  auto potential = [&](size_t i) {
    if (!known[i]) {
      potentials[i] = reductionPotential(v, table[i], h);
      known[i] = true;
    }
    return potentials[i];
  };
  struct Request {
    const RedoxPair *pair;
    double extent;
  };
  struct Budget {
    SpeciesId id;
    double wanted;
  };
  array<Request, max_couples * max_couples> requests;
  array<Budget, max_couples * 4> budget;
  size_t count = 0, used = 0;
  auto demand = [&](SpeciesId id) -> double & {
    for (size_t i = 0; i < used; ++i)
      if (budget[i].id == id)
        return budget[i].wanted;
    if (used == budget.size())
      throw length_error("redox budget");
    budget[used] = {id, 0};
    return budget[used++].wanted;
  };
  // Evaluate every rate against the same initial activities. Newly produced
  // oxidants can only enter the competition on the next integration step.
  for (const auto &pair : data.pairs) {
    if (!accepts[pair.acceptor] || !donates[pair.donor])
      continue;
    const auto &a = table[pair.acceptor];
    const auto &b = table[pair.donor];
    double modifier = 1;
    if (!allowed(v, b, a, modifier) || !allowed(v, a, b, modifier))
      continue;
    double limiting = 1e100;
    for (auto [id, k] : pair.terms)
      if (k < 0) {
        const double mol = available(v, id);
        if (mol <= presence) {
          limiting = 0;
          break;
        }
        limiting = min(limiting, mol / -k);
      }
    if (limiting <= 0)
      continue;
    const double voltage = potential(pair.acceptor) - potential(pair.donor) - a.eta_red - b.eta_ox;
    if (!(voltage > 0))
      continue;
    // Symmetric Butler–Volmer driving force, evaluated in a bounded domain.
    // Acceleration is capped by transport, even for strongly exergonic pairs.
    const double u = min(50., .5 * F * voltage / (R * T));
    const double log_exchange = .5 * ((a.log10_A + b.log10_A) * numbers::ln10 - (a.Ea + b.Ea) / (R * T));
    const double rate =
        modifier * min({a.diffusion, b.diffusion, exp(clamp(log_exchange, -700., 30.)) * 2 * sinh(u)});
    // A dosing event resolves the initial contact of fast couples. Slow
    // pathways (including filmed surfaces) require elapsed simulation time.
    const double dt = seconds > 0 ? seconds : (a.on_contact && b.on_contact && rate >= 100 ? 1. / 60 : 0.);
    double extent = limiting * (-expm1(-dt * rate));
    if (b.surface_speed > 0 && v.shape) {
      const double left = v.get(b.reductant);
      const double r = max(0., cbrt(left) - seconds * b.surface_speed);
      extent = min(extent, .5 * (left - r * r * r));
    }
    if (extent <= 1e-16)
      continue;
    for (auto [id, k] : pair.terms)
      if (k < 0)
        demand(id) -= k * extent;
    requests[count++] = {&pair, extent};
  }
  for (size_t i = 0; i < count; ++i) {
    double fraction = 1;
    for (auto [id, k] : requests[i].pair->terms)
      if (k < 0)
        fraction = min(fraction, available(v, id) / demand(id));
    requests[i].extent *= fraction;
  }
  double surface = 0;
  for (size_t i = 0; i < count; ++i) {
    const auto &[reaction, extent] = requests[i];
    for (auto [id, k] : reaction->terms) {
      v.mol[id] = max(0., v.get(id) + extent * k);
      emitProduct(v, data.species[id], extent * k);
    }
    v.temp += reaction->heat * extent / v.capacity;
    v.record(reaction->equation);
    const auto &donor = table[reaction->donor];
    if (donor.surface_speed > 0) {
      const auto flag = donor.id == "Na" ? CHEM_SODIUM_WATER : CHEM_POTASSIUM_WATER;
      v.milestones |= flag;
      v.flashes |= flag;
      surface += extent;
    }
  }
  if (v.shape && seconds > 0 && surface > 0) {
    v.h2_rate = surface / seconds;
    v.surface_h2 += surface;
    if (!v.sealed && v.shape == CHEM_SHAPE_NARROW) {
      v.narrow_seconds += seconds;
      if (v.narrow_seconds >= h2_stress_seconds && v.surface_h2 > h2_stress_moles)
        v.fracture |= CHEM_HYDROGEN_BREAK;
    }
  }
  if (v.get("NO") > v.get("mouthNO2") && !v.atmosphere) {
    v.mol["mouthNO2"] = v.get("NO");
    v.mol["airO2Used"] = .5 * v.get("NO");
  }
  return count > 0;
}
} // namespace chem
