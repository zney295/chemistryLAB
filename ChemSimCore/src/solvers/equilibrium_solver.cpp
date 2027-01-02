#include "solvers/equilibrium_solver.hpp"
#include "organic/mol_graph.hpp"
#include "solvers/acid_base.hpp"
#include <cmath>
#include <numbers>
#include <stdexcept>

using namespace std;
namespace chem {
namespace {
using State = EquilibriumState;
constexpr int B = State::max_basis, P = State::max_solids, D = B + P;
constexpr double ln10 = numbers::ln10;
using Vector = array<double, D>;
using Matrix = array<Vector, D>;
double concentration(double y) {
  return exp(clamp(y, -700., 30.));
}

struct Pool {
  SpeciesId id;
  const Species *sp;
  double total;
  int column = -1;
  int z() const { return sp->charge - sp->protons; }
};
struct Row {
  const EquilibriumRule *rule;
  int columns[2], coefficients[2];
  double offset, scale;
  double logValue(const Vector &x) const {
    return offset + coefficients[0] * x[columns[0]] + coefficients[1] * x[columns[1]];
  }
};
struct Evaluation {
  Vector residual{};
  double potential = 0, strength = 0, norm2 = 0, mass_error = 0, phase_error = 0;
  array<double, State::max_complexes> secondary{};
};

// Positive definite liquid Hessian. The diagonal floor is relative to the
// diagonal itself, so a trace ion does not inherit the solvent's scale.
bool ldlt(Matrix &a, Vector &b, int n) {
  for (int j = 0; j < n; ++j) {
    double pivot = a[j][j];
    for (int k = 0; k < j; ++k)
      pivot -= a[j][k] * a[j][k] * a[k][k];
    pivot = max(pivot, max(1e-300, 1e-15 * a[j][j]));
    if (!isfinite(pivot))
      return false;
    a[j][j] = pivot;
    for (int i = j + 1; i < n; ++i) {
      for (int k = 0; k < j; ++k)
        a[i][j] -= a[i][k] * a[j][k] * a[k][k];
      a[i][j] /= pivot;
      b[i] -= a[i][j] * b[j];
    }
  }
  for (int i = n - 1; i >= 0; --i) {
    b[i] /= a[i][i];
    for (int j = i + 1; j < n; ++j)
      b[i] -= a[j][i] * b[j];
  }
  return true;
}
bool lu(Matrix &a, Vector &b, int n) {
  for (int i = 0; i < n; ++i) {
    double scale = 0;
    for (int j = 0; j < n; ++j)
      scale = max(scale, abs(a[i][j]));
    if (!(scale > 0))
      return false;
    for (int j = 0; j < n; ++j)
      a[i][j] /= scale;
    b[i] /= scale;
  }
  for (int j = 0; j < n; ++j) {
    int k = j;
    for (int i = j + 1; i < n; ++i)
      if (abs(a[i][j]) > abs(a[k][j]))
        k = i;
    if (abs(a[k][j]) < 1e-12)
      return false;
    if (k != j) {
      swap(a[k], a[j]);
      swap(b[k], b[j]);
    }
    for (int i = j + 1; i < n; ++i) {
      const double f = a[i][j] / a[j][j];
      if (f == 0)
        continue;
      for (int p = j + 1; p < n; ++p)
        a[i][p] -= f * a[j][p];
      b[i] -= f * b[j];
    }
  }
  for (int i = n - 1; i >= 0; --i) {
    for (int j = i + 1; j < n; ++j)
      b[i] -= a[i][j] * b[j];
    b[i] /= a[i][i];
  }
  return true;
}

enum class Mode { liquid, fischer, active };
struct Tableau {
  const Vessel &v;
  const SpeciesRegistry &reg;
  const SpeciesId H, OH;
  const double L, ln_kw;
  double g = 0, fixed_charge = 0, fixed_strength = 0, basic = 0;
  array<Pool, 64> pools{};
  int count = 0, n = 1, ns = 0, nc = 0;
  array<Row, P> solids{};
  array<Row, State::max_complexes> complexes{};
  array<bool, P> active{};
  array<Pool *, B> basis{};
  Vector scale{};
  EquilibriumResult result{};
  explicit Tableau(const Vessel &vessel)
      : v(vessel), reg(v.mol.registry()), H(reg.require("H")), OH(reg.require("OH")), L(v.aqueous),
        ln_kw(log(kw(v.temp))) {
    // Field amounts are analytical pools, including existing deposits and
    // terminal complexes. Only participating components need Newton columns.
    for(const auto& [_,p]:v.products) {
      const int z=p.molecule->charge;
      fixed_charge+=z*p.moles/L;
      fixed_strength+=.5*z*z*p.moles/L;
    }
    basic = v.get(OH);
    for (auto id : v.mol.ids()) {
      const double mol = v.get(id);
      if (mol > 0 && id != H && id != OH && reg[id].phase == Phase::aqueous &&
          (reg[id].charge || !reg[id].pKa.empty() || reg[id].hydrolysis))
        pool(id).total += mol / L;
    }
    for (const auto &rule : v.data().equilibria) {
      if (v.temp >= rule.max_temp_c)
        continue;
      const double mol = v.get(rule.product);
      if (!(mol > 0))
        continue;
      for (auto [id, k] : rule.terms) {
        if (k > 0) {
          if (!rule.ksp)
            pool(id).total = 0;
        } else if (id == OH)
          basic -= k * mol;
        else
          pool(id).total -= k * mol / L;
      }
    }
    basic -= v.get(H);
    const bool has_base = basic > 1e-13 || v.get("C") || v.get("S") || v.get("N") > v.get("boundN") + 1e-12;
    for (const auto &r : v.data().equilibria) {
      if (v.temp >= r.max_temp_c)
        continue;
      if (r.needs_base && !has_base && !v.get(r.product))
        continue;
      Row a{};
      a.rule = &r;
      a.scale = 1e100;
      Pool *parts[2]{};
      int j = 0;
      bool missing = false;
      for (auto [id, k] : r.terms)
        if (k < 0) {
          if (id != OH) {
            parts[j] = findPool(id);
            if (!parts[j] && v.get(id) > 0) {
              parts[j] = &pool(id);
              parts[j]->total = v.get(id) / L;
            }
            if (!parts[j] || !(parts[j]->total > 0)) {
              missing = true;
              break;
            }
            a.scale = min(a.scale, parts[j]->total / -k);
          }
          a.coefficients[j++] = id == OH ? k : -k;
        }
      if (missing)
        continue;
      for (j = 0; j < 2; ++j)
        if (auto *p = parts[j]) {
          if (p->column < 0) {
            if (n == B)
              throw length_error("equilibrium basis");
            p->column = n;
            scale[n] = p->total;
            basis[n++] = p;
          }
          a.columns[j] = p->column;
        }
      if (r.ksp) {
        if (ns == P)
          throw length_error("solid phases");
        // Eliminate alternate polymorphs before solving the KKT system.
        if (!r.polymorph_group.empty()) {
          int other = 0;
          for (; other < ns; ++other)
            if (solids[other].rule->polymorph_group == r.polymorph_group)
              break;
          if (other < ns) {
            const auto &old = *solids[other].rule;
            if (tie(r.ksp, r.id) < tie(old.ksp, old.id))
              solids[other] = a;
            continue;
          }
        }
        solids[ns++] = a;
      } else {
        if (nc == State::max_complexes)
          throw length_error("coordination steps");
        complexes[nc++] = a;
      }
    }
    scale[0] = 1e-6;
    for (int i = 0; i < count; ++i) {
      const auto &p = pools[i];
      fixed_charge += p.z() * p.total;
      scale[0] += max(1, abs(p.z())) * p.total;
    }
    for (int i = 0; i < ns; ++i)
      scale[n + i] = 1;
  }
  Pool *findPool(SpeciesId id) {
    for (int i = 0; i < count; ++i)
      if (pools[i].id == id)
        return &pools[i];
    return nullptr;
  }
  Pool &pool(SpeciesId id) {
    if (auto *p = findPool(id))
      return *p;
    if (count == int(pools.size()))
      throw length_error("analytical components");
    auto &p = pools[count++];
    p = {id, &reg[id], 0};
    return p;
  }
  void constants(double log_gamma) {
    g = log_gamma;
    auto set = [&](Row &row) {
      const auto &rule = *row.rule;
      double beta = rule.log_beta;
      if (rule.alkaline_log_beta && row.scale >= .005 && basic / L > .02 && basic / L >= 1.9 * row.scale)
        beta = rule.alkaline_log_beta;
      const int z = reg[rule.product].charge;
      row.offset = (rule.ksp ? -log(rule.ksp) : ln10 * beta - g * z * z) +
                   clamp(rule.dlnK_dT * (v.temp - 25.), -15., 15.);
      for (int j = 0; j < 2; ++j) {
        const int col = row.columns[j];
        if (!col)
          row.offset -= row.coefficients[j] * (ln_kw - g);
        else {
          const int charge = basis[col]->z();
          row.offset += row.coefficients[j] * g * charge * charge;
        }
      }
    };
    for (int i = 0; i < ns; ++i)
      set(solids[i]);
    for (int i = 0; i < nc; ++i)
      set(complexes[i]);
  }
  Vector initial(bool warm) {
    Vector x{};
    const State &prev = v.equilibrium;
    if (warm && prev.count == n && prev.volume > 0) {
      for (int i = 1; i < n; ++i)
        warm &= prev.ids[i] == basis[i]->id;
      if (warm) {
        copy_n(prev.y.begin(), n, x.begin());
        for (int i = 0; i < ns; ++i)
          x[n + i] = v.get(solids[i].rule->product) / (L * solids[i].scale);
        result.warm = true;
        return x;
      }
    }
    const auto charge = [&](double ph) {
      const double h = -ph * ln10;
      double sum = fixed_charge + concentration(h - g) - concentration(ln_kw - h - g);
      for (int i = 0; i < count; ++i)
        if (pools[i].total > 0)
          sum += pools[i].total * distribution(*pools[i].sp, h, g).mean;
      return sum;
    };
    x[0] = -ln10 * brentPH(charge) - g;
    for (int i = 1; i < n; ++i)
      x[i] = log(scale[i]) - distribution(*basis[i]->sp, x[0] + g, g).ln_partition;
    // Move the most strongly bound metal into range before the first exp().
    for (int i = 0; i < nc; ++i) {
      const auto &a = complexes[i];
      const int j = (a.columns[0] && (a.coefficients[0] == 1 && basis[a.columns[0]]->z() > 0)) ? 0 : 1;
      if (a.columns[j])
        x[a.columns[j]] -= max(0., a.logValue(x) - log(a.scale)) / a.coefficients[j];
    }
    return x;
  }
  Evaluation evaluate(const Vector &x, Mode mode, Matrix *matrix = nullptr) const {
    const int dim = mode == Mode::liquid ? n : n + ns;
    if (matrix)
      for (int i = 0; i < dim; ++i)
        fill_n((*matrix)[i].begin(), dim, 0.);
    Evaluation e;
    const double h = concentration(x[0]), oh = concentration(ln_kw - x[0] - 2 * g);
    e.residual[0] = h - oh + fixed_charge;
    e.potential = h + oh + x[0] * fixed_charge;
    e.strength = fixed_strength + .5 * (h + oh);
    if (matrix)
      (*matrix)[0][0] = h + oh;
    // For nonparticipating acids we can eliminate the mass row analytically.
    // d ln Z/d ln H = E[protons], d² ln Z/d ln H² = Var[protons].
    for (int i = 0; i < count; ++i) {
      const auto &p = pools[i];
      if (!(p.total > 0))
        continue;
      const Distribution d = distribution(*p.sp, x[0] + g, g);
      const int j = p.column;
      const double c = j < 0 ? p.total : concentration(x[j] + d.ln_partition);
      e.potential += j < 0 ? c * d.ln_partition : c - p.total * x[j];
      e.strength += .5 * c * d.z2(p.z());
      e.residual[0] += c * d.mean;
      if (matrix)
        (*matrix)[0][0] += c * d.variance;
      if (j < 0)
        continue;
      e.residual[j] = c - p.total;
      if (matrix) {
        (*matrix)[j][j] = c;
        (*matrix)[0][j] = (*matrix)[j][0] = c * d.mean;
        (*matrix)[0][0] += c * d.mean * d.mean;
      }
    }
    for (int i = 0; i < nc; ++i) {
      const auto &a = complexes[i];
      const double c = e.secondary[i] = concentration(a.logValue(x));
      const int z = reg[a.rule->product].charge;
      e.strength += .5 * c * z * z;
      e.potential += c;
      for (int j = 0; j < 2; ++j) {
        const int r = a.columns[j];
        const double d = c * a.coefficients[j];
        e.residual[r] += d;
        if (matrix)
          for (int k = 0; k < 2; ++k)
            (*matrix)[r][a.columns[k]] += d * a.coefficients[k];
      }
    }
    for (int r = n; r < dim; ++r) {
      const auto &a = solids[r - n];
      const double t = x[r], omega = -a.logValue(x);
      double dt = 0, dq = 1;
      if (mode == Mode::fischer) {
        constexpr double eps = 1e-12;
        const double radius = sqrt(t * t + omega * omega + eps * eps);
        // Rationalize the positive quadrant to retain digits near saturation.
        e.residual[r] =
            t + omega > 0 ? (eps * eps - 2 * t * omega) / (radius + t + omega) : radius - t - omega;
        dt = t / radius - 1;
        dq = 1 - omega / radius;
      } else if (active[r - n]) {
        e.residual[r] = -omega;
      } else {
        e.residual[r] = t;
        dt = 1;
        dq = 0;
      }
      if (matrix)
        (*matrix)[r][r] = dt;
      for (int j = 0; j < 2; ++j) {
        const int col = a.columns[j];
        const double k = a.coefficients[j];
        e.residual[col] += k * t * a.scale;
        if (matrix) {
          (*matrix)[col][r] = a.scale * k;
          (*matrix)[r][col] = dq * k;
        }
      }
      e.phase_error = max(e.phase_error, abs(e.residual[r]));
    }
    for (int i = 0; i < dim; ++i) {
      const double f = e.residual[i] / scale[i];
      e.norm2 += f * f;
      if (i < n)
        e.mass_error = max(e.mass_error, abs(e.residual[i]));
    }
    return e;
  }

  bool newton(Vector &x, Mode mode) {
    Matrix matrix;
    const int dim = mode == Mode::liquid ? n : n + ns;
    for (int iter = 0; iter < 96; ++iter) {
      ++result.iterations;
      const auto e = evaluate(x, mode, &matrix);
      result.max_residual = e.mass_error;
      result.saturation_error = e.phase_error;
      if (e.mass_error < 2e-12 * max(1., scale[0]) && e.norm2 < 1e-19)
        return true;
      Vector step{};
      for (int i = 0; i < dim; ++i)
        step[i] = -e.residual[i];
      if (mode == Mode::liquid ? !ldlt(matrix, step, n) : !lu(matrix, step, dim))
        return false;
      double slope = 0, alpha = 1;
      for (int i = 0; i < dim; ++i) {
        if (!isfinite(step[i]))
          return false;
        if (i < n && abs(step[i]) > 4)
          alpha = min(alpha, 4 / abs(step[i]));
        slope += step[i] * e.residual[i];
      }
      bool accepted = false;
      for (int j = 0; j < 23; ++j, alpha *= .5) {
        Vector trial = x;
        for (int i = 0; i < dim; ++i) {
          trial[i] += alpha * step[i];
          if (i < n)
            trial[i] = clamp(trial[i], -700., 30.);
        }
        const auto next = evaluate(trial, mode);
        const bool decrease = next.norm2 <= (1 - 1e-4 * alpha) * e.norm2;
        const bool armijo =
            mode == Mode::liquid && slope < 0 && next.potential < e.potential + 1e-4 * alpha * slope;
        if (decrease || armijo) {
          x = trial;
          accepted = true;
          break;
        }
      }
      if (!accepted)
        return false;
    }
    return false;
  }
  bool activeSet(Vector &x) {
    result.active_set = true;
    active.fill(false);
    for (int i = 0; i < ns; ++i)
      x[n + i] = 0;
    if (!newton(x, Mode::liquid))
      return false;
    for (int attempt = 0; attempt < 4 * ns + 4; ++attempt) {
      int add = -1, remove = -1;
      double worst = 1e-10, negative = -1e-12;
      for (int i = 0; i < ns; ++i) {
        if (active[i]) {
          if (x[n + i] < negative) {
            negative = x[n + i];
            remove = i;
          }
        } else if (const double si = solids[i].logValue(x); si > worst) {
          worst = si;
          add = i;
        }
      }
      if (remove >= 0) {
        active[remove] = false;
        x[n + remove] = 0;
      } else if (add >= 0)
        active[add] = true;
      else
        return true;
      if (!newton(x, Mode::active))
        return false;
    }
    return false;
  }
  bool solve(Vector &x, bool force_active) {
    if (!force_active) {
      if (result.warm && newton(x, ns ? Mode::fischer : Mode::liquid))
        return true;
      if (result.warm)
        x = initial(false);
      if (newton(x, Mode::liquid)) {
        bool saturated = false;
        for (int i = 0; i < ns; ++i)
          saturated |= solids[i].logValue(x) > 0;
        if (!saturated)
          return true;
        const auto liquid = x;
        if (newton(x, Mode::fischer))
          return true;
        x = liquid;
      }
    }
    if (activeSet(x))
      return true;
    // A simultaneous jump of many orders of magnitude in several Ksp
    // constraints may exhaust the line search (especially mixed sulfides).
    // Continue from the soluble state in log Ksp, restoring every physical
    // constant before returning. This path is only used for difficult starts.
    x = initial(false);
    if (!newton(x, Mode::liquid))
      return false;
    array<double, P> shift{}, original{};
    for (int i = 0; i < ns; ++i) {
      original[i] = solids[i].offset;
      shift[i] = max(0., solids[i].logValue(x) + .5);
    }
    double t = 0, step = .125;
    while (t < 1 && step >= 1e-5) {
      Vector trial = x;
      const double next = min(1., t + step);
      for (int i = 0; i < ns; ++i)
        solids[i].offset = original[i] - (1 - next) * shift[i];
      if (newton(trial, Mode::fischer)) {
        x = trial;
        t = next;
        step *= 1.5;
      } else
        step *= .5;
    }
    for (int i = 0; i < ns; ++i)
      solids[i].offset = original[i];
    return t == 1;
  }

  void publish(Vessel &out, const Vector &x) {
    const auto e = evaluate(x, Mode::fischer);
    auto &state = out.equilibrium;
    state.h = concentration(x[0] + g);
    state.strength = e.strength;
    state.count = n;
    state.complexes = nc;
    state.ids[0] = H;
    copy_n(x.begin(), n, state.y.begin());
    for (int i = 1; i < n; ++i)
      state.ids[i] = basis[i]->id;
    array<double, State::max_complexes> aq{};
    array<double, P> precip{};
    bool quantitative = false;
    for (int j = 0; j < ns; ++j) {
      const double amount = clamp(x[n + j], 0., 1.) * solids[j].scale * L;
      precip[j] = amount > 1e-14 ? amount : 0.;
    }
    for (int i = 0; i < nc; ++i) {
      const auto &a = complexes[i];
      const auto &r = *a.rule;
      state.secondary[i] = r.product;
      state.molarity[i] = e.secondary[i];
      if (r.pooled)
        continue;
      aq[i] = e.secondary[i] * L;
      if (aq[i] < 1e-12 && !v.get(r.product))
        aq[i] = 0;
      // Resolve the last sub-resolution fraction at a calibrated quantitative
      // endpoint. Move the corresponding solid and ligands together, so this
      // remains a balanced reaction even at exact equivalence.
      if (r.endpoint_molar && a.scale >= .005 && basic / L > .02 &&
          a.scale - e.secondary[i] < r.endpoint_molar) {
        for (int j = 0; j < ns; ++j) {
          if (!precip[j])
            continue;
          const auto &s = solids[j];
          for (int k = 0; k < 2; ++k)
            if (s.columns[k] && !s.columns[1 - k] && s.coefficients[k] == 1 &&
                basis[s.columns[k]]->total == a.scale &&
                (a.columns[0] == s.columns[k] || a.columns[1] == s.columns[k])) {
              const double extra = max(0., a.scale * L - aq[i]);
              if (extra > precip[j] + 1e-12)
                continue;
              precip[j] = max(0., precip[j] - extra);
              aq[i] = a.scale * L;
              state.molarity[i] = a.scale;
              quantitative = true;
            }
        }
      }
    }
    // Apply changes to the stoichiometric ledger, never reconstruct totals
    // from rounded free concentrations. OH may come from solvent hydrolysis.
    double hydroxide = out.get(OH);
    double largest = 0;
    const EquilibriumRule *event = nullptr;
    auto replace = [&](const EquilibriumRule &r, double amount) {
      const double delta = amount - out.get(r.product);
      if (abs(delta) < 1e-15)
        return;
      out.mol[r.product] = amount;
      for (auto [id, k] : r.terms)
        if (k < 0) {
          if (id == OH)
            hydroxide += k * delta;
          else
            out.mol[id] += k * delta;
        }
      if (r.id == "PbI2" && delta > 1e-13)
        out.milestones |= CHEM_GOLDEN_RAIN;
      if (abs(delta) > max(largest, 1e-13) && !r.equation.empty()) {
        event = &r;
        largest = abs(delta);
      }
    };
    for (const auto &r : v.data().equilibria) {
      if (r.ksp && out.temp < r.max_temp_c) {
        double amount = 0;
        for (int j = 0; j < ns; ++j)
          if (solids[j].rule == &r)
            amount = precip[j];
        replace(r, amount);
      }
    }
    for (int j = 0; j < nc; ++j)
      replace(*complexes[j].rule, aq[j]);
    for (int j = 1; j < n; ++j) {
      const auto id = basis[j]->id;
      if (out.get(id) < 0) {
        if (out.get(id) < -1e-10)
          throw runtime_error("negative component in equilibrium");
        out.mol[id] = 0;
      }
    }
    if (abs(hydroxide - out.get(OH)) > 1e-15) {
      const double neutral = min(hydroxide, out.get(H));
      if (abs(neutral) > 1e-15) {
        out.mol[H] -= neutral;
        out.mol["H2O"] += neutral;
        hydroxide -= neutral;
      }
      out.mol[OH] = max(0., hydroxide);
    }
    if (event)
      out.record(event->equation);
    state.volume = L;
    state.temperature = out.temp;
    state.nonideal = out.activity != Vessel::Activity::ideal;
    state.revision = out.mol.version();
    if (quantitative) {
      state.h = concentration(
          -ln10 * brentPH([&](double ph) { return balance(out, concentration(-ln10 * ph)).charge; }));
      state.strength = balance(out, state.h).strength;
      state.y[0] = log(state.h) - g;
    }
  }
};
} // namespace

bool freshSpeciation(const Vessel &v) {
  const auto &s = v.equilibrium;
  return s.count && s.volume == v.aqueous && s.temperature == v.temp && s.revision == v.mol.version() &&
         s.nonideal == (v.activity != Vessel::Activity::ideal);
}
double speciatedMolarity(const Vessel &v, SpeciesId id) {
  if (id == no_species || v.aqueous <= 0)
    return 0;
  const auto &s = v.equilibrium;
  const auto &sp = v.mol.registry()[id];
  if (freshSpeciation(v)) {
    for (int i = 0; i < s.count; ++i)
      if (s.ids[i] == id)
        return concentration(s.y[i]);
    for (int i = 0; i < s.complexes; ++i)
      if (s.secondary[i] == id)
        return s.molarity[i];
  }
  const double g = v.activity == Vessel::Activity::ideal ? 0 : logGammaUnit(s.strength);
  if (sp.name == "H")
    return hydrogen(v) / exp(g);
  if (sp.name == "OH")
    return kw(v.temp) / (hydrogen(v) * exp(g));
  if (sp.pKa.empty() && !sp.hydrolysis)
    return v.get(id) / v.aqueous;
  return v.get(id) / v.aqueous * concentration(-distribution(sp, log(hydrogen(v)), g).ln_partition);
}
double activity(const Vessel &v, SpeciesId id, double h) {
  const auto &sp = v.mol.registry()[id];
  if (sp.phase == Phase::solid || sp.name == "H2O")
    return 1;
  if (sp.name == "H")
    return h;
  if (sp.name == "OH")
    return kw(v.temp) / h;
  const int z = sp.charge - sp.protons;
  const double g = v.activity == Vessel::Activity::ideal ? 0 : logGammaUnit(v.equilibrium.strength);
  return speciatedMolarity(v, id) * concentration(z * z * g);
}
EquilibriumResult equilibrate(Vessel &v, bool force_active_set) {
  if (v.aqueous <= 0)
    return {true};
  if (!force_active_set && freshSpeciation(v))
    return {true, false, true};
  Tableau t(v);
  const bool nonideal = v.activity != Vessel::Activity::ideal;
  double g = nonideal ? logGammaUnit(v.equilibrium.strength) : 0;
  t.constants(g);
  auto x = t.initial(true);
  for (int i = 0; i < 24; ++i) {
    if (!t.solve(x, force_active_set))
      return t.result;
    if (!nonideal)
      break;
    const double next = logGammaUnit(t.evaluate(x, Mode::fischer).strength);
    if (abs(g - next) < 1e-9 || i == 23)
      break;
    g = .3 * g + .7 * next;
    t.constants(g);
    t.result.warm = true;
  }
  t.publish(v, x);
  t.result.converged = true;
  return t.result;
}
} // namespace chem
