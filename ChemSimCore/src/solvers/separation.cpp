#include "solvers/separation.hpp"
#include "solvers/acid_base.hpp"
#include "solvers/equilibrium_solver.hpp"
#include "solvers/thermal_phase.hpp"
#include <cmath>
#include <numeric>
#include <stdexcept>

using namespace std;
namespace chem {
namespace {
using organic::Compound;
using organic::Group;
constexpr double R = 8.31446261815324;
void validate(Vessel &v) {
  if (!isfinite(v.temp) || v.temp <= -273.15 || v.aqueous < 0 || !isfinite(v.aqueous) ||
      !isfinite(v.capacity) || v.capacity < 12 || !fitsLiquid(v) || !equilibrate(v).converged)
    throw invalid_argument("separation capacity or solution");
  for (auto id : v.mol.ids())
    if (!isfinite(v.get(id)) || v.get(id) < -1e-12)
      throw invalid_argument("separation inventory");
  v.mol.compact();
}
void heatCapacity(Vessel &destination, double temp, double capacity) {
  destination.temp += (temp - destination.temp) * capacity / (destination.capacity + capacity);
  destination.capacity += capacity;
}
void transfer(Vessel &from, Vessel &to, const Compound &c, double moles) {
  if (moles <= 0)
    return;
  organic::addAmount(from, c, -moles);
  if (&from.data() == &to.data())
    organic::addAmount(to, c, moles);
  else if (c.id == no_species)
    organic::addAmount(to, organic::identify(to, c.molecule->graph), moles);
  else {
    const auto &src = from.mol.registry()[c.id];
    const auto id = to.mol.registry().require(src.name);
    const auto &dst = to.mol.registry()[id];
    if (src.atoms != dst.atoms || src.charge != dst.charge)
      throw invalid_argument("receiver catalog");
    to.mol[id] += moles;
  }
}
} // namespace

double logDistribution(const organic::Molecule &m, double ph, const Species *known) {
  if (!isfinite(ph))
    throw invalid_argument("partition pH");
  if (m.charge)
    return -30;
  double logD = m.logP;
  const auto ionization = [](double exponent) { return log10(1 + pow(10., clamp(exponent, -100., 100.))); };
  // Neutral forms can cross the interface. An acid's charged fraction
  // increases with pH, whereas an amine's conjugate acid does the reverse.
  if (known && !known->pKa.empty()) {
    const double pka = known->pKa.front();
    return logD - ionization(known->protons ? ph - pka : pka - ph);
  }
  for (const auto &site : m.sites) {
    if (site.group == Group::Acid)
      logD -= ionization(ph - 4.5);
    if (site.group == Group::Phenol)
      logD -= ionization(ph - 10.);
    if (site.group == Group::Amine) {
      const bool aryl = m.graph.atoms[site.partner].aromatic;
      logD -= ionization((aryl ? 4.6 : 10.5) - ph);
    }
  }
  return logD;
}
double organicFraction(double logD, double organic_l, double aqueous_l) {
  if (!isfinite(logD) || !(organic_l > 0) || !(aqueous_l > 0))
    throw invalid_argument("phase ratio");
  return 1 / (1 + (aqueous_l / organic_l) * pow(10., clamp(-logD, -100., 100.)));
}

bool extractLLE(Vessel &funnel, Vessel &org, Vessel &aq) {
  if (&funnel == &org || &funnel == &aq || &org == &aq)
    throw invalid_argument("same vessel");
  const double vo = organicVolume(funnel), vw = funnel.aqueous;
  if (vo <= 1e-12 || vw <= 1e-12 || funnel.get("H2O") <= 1e-12)
    throw invalid_argument("two phases required");
  Vessel src = funnel, o = org, w = aq;
  const double ph = -log10(max(hydrogen(funnel), 1e-30));
  double mass_o = 0, mass_w = 0;
  for (auto id : funnel.mol.ids()) {
    const auto &s = funnel.mol.registry()[id];
    const double n = funnel.get(id);
    if (n <= 0 || s.phase == Phase::solid || s.phase == Phase::gas || s.name == "airO2Used" ||
        s.name == "mouthNO2")
      continue;
    double to_o = 0;
    if (s.phase == Phase::organic || s.name == "Iorg") {
      to_o = n;
      mass_o += n * s.mass;
    } else if (s.molecule) {
      to_o = n * organicFraction(logDistribution(*s.molecule, ph, &s), vo, vw);
      if (s.name == "Ac")
        to_o = min(to_o, max(0., n - funnel.get("boundAc")));
    } else
      mass_w += n * s.mass;
    Compound c{id, s.molecule, n};
    transfer(src, o, c, to_o);
    transfer(src, w, c, n - to_o);
  }
  for (const auto &[key, p] : funnel.products) {
    const double to_o = p.moles * organicFraction(logDistribution(*p.molecule, ph), vo, vw);
    Compound c{no_species, p.molecule, p.moles};
    transfer(src, o, c, to_o);
    transfer(src, w, c, p.moles - to_o);
  }
  const double density_o = mass_o / (vo * 1000);
  const double density_w = max(1., mass_w / (vw * 1000));
  const double fraction = vo * density_o / (vo * density_o + vw * density_w);
  const double capacity = max(0., src.capacity - 12.);
  heatCapacity(o, src.temp, capacity * fraction);
  heatCapacity(w, src.temp, capacity * (1 - fraction));
  o.blind |= src.blind;
  w.blind |= src.blind;
  src.capacity = 12;
  w.aqueous += vw;
  w.dilution += src.dilution;
  if (src.indicator)
    w.indicator = src.indicator;
  src.indicator = 0;
  src.dilution = 0;
  src.aqueous = 0;
  src.equilibrium = {};
  validate(src);
  validate(o);
  validate(w);
  funnel = move(src);
  org = move(o);
  aq = move(w);
  return density_o > density_w;
}

double vaporPressureAtm(const Fluid &f, double temp_c) {
  if (!(temp_c > -273.15) || !(f.bp_c > -273.15) || !(f.vaporization_j_mol > 0))
    throw invalid_argument("vapor pressure");
  if (f.antoine[1] > 0 && temp_c >= f.range_c[0] && temp_c <= f.range_c[1]) {
    const auto [a, b, c] = f.antoine;
    return pow(10., clamp(a - b / (temp_c + c), -30., 30.)) / 760.;
  }
  const double exponent = f.vaporization_j_mol / R * (1 / (273.15 + f.bp_c) - 1 / (273.15 + temp_c));
  return exp(clamp(exponent, -70., 70.));
}
namespace {
struct Volatile {
  Compound c;
  Fluid fluid;
  double mass, ml_per_mol;
  bool separate = false, water = false, ethanol = false;
  double vapor = 0;
};
vector<Volatile> volatilePool(const Vessel &v) {
  vector<Volatile> batch;
  for (auto id : v.mol.ids()) {
    const auto &s = v.mol.registry()[id];
    if (!s.fluid.volatile_liquid)
      continue;
    const double moles = v.get(id) - (s.name == "Ac" ? v.get("boundAc") : 0);
    if (moles <= 1e-14)
      continue;
    batch.push_back({{id, s.molecule, moles},
                     s.fluid,
                     s.mass,
                     s.name == "ester" ? 97.68 : s.mass / s.density,
                     s.phase == Phase::organic,
                     s.name == "H2O",
                     s.name == "EtOH"});
  }
  // No measured vapor-pressure curve for novel neutral products. Estimate
  // Tb from the graph, and use Trouton's rule for the latent heat.
  for (const auto &[_, entry] : v.products) {
    const auto &m = *entry.molecule;
    if (m.charge || m.mass <= 0 || entry.moles <= 1e-14)
      continue;
    Fluid f;
    f.bp_c = m.bp_c;
    f.vaporization_j_mol = 88 * (m.bp_c + 273.15);
    batch.push_back({{no_species, entry.molecule, entry.moles}, f, m.mass, m.mass / .95});
  }
  return batch;
}
double bubble(const vector<Volatile> &batch, double pressure, bool head = false) {
  if (!(pressure > 0 && pressure <= 100) || batch.empty())
    throw invalid_argument("vapor pool");
  double lo = -250, hi = 1600;
  for (int i = 0; i < 55; ++i) {
    const double t = .5 * (lo + hi);
    double residual = 0;
    for (const auto &item : batch)
      residual += (head ? item.vapor : item.c.moles) * (vaporPressureAtm(item.fluid, t) - pressure);
    if (residual > 0)
      hi = t;
    else
      lo = t;
  }
  return .5 * (lo + hi);
}
void vaporComposition(vector<Volatile> &batch, double temp_c, int plates) {
  double total = 0;
  Volatile *water = nullptr;
  Volatile *ethanol = nullptr;
  for (auto &item : batch) {
    item.vapor = item.c.moles * pow(vaporPressureAtm(item.fluid, temp_c), plates);
    total += item.vapor;
    if (item.water)
      water = &item;
    if (item.ethanol)
      ethanol = &item;
  }
  if (!(total > 0) || !isfinite(total))
    throw invalid_argument("Fenske normalization");
  for (auto &item : batch)
    item.vapor /= total;
  // 95.6 wt% is not a mole fraction. Apply the binary bound to the
  // ethanol/water submixture only, with no artificial water in pure ethanol.
  if (water && ethanol && water->c.moles > 0 && ethanol->c.moles > 0) {
    const double pair = ethanol->vapor + water->vapor;
    if (pair <= 0)
      return;
    const double limit = (.956 / ethanol->mass) / (.956 / ethanol->mass + .044 / water->mass);
    const double feed = ethanol->c.moles / (ethanol->c.moles + water->c.moles);
    const double ratio = feed <= limit ? min(limit, ethanol->vapor / pair)
                                       : limit + (feed - limit) / (1 + plates * (1 - feed) / (1 - limit));
    ethanol->vapor = pair * ratio;
    water->vapor = pair * (1 - ratio);
  }
}
} // namespace
double bubblePoint(const Vessel &v) {
  const auto batch = volatilePool(v);
  return batch.empty() ? v.temp : bubble(batch, v.pressure_atm);
}

Distillation distillStep(Vessel &pot, Vessel &receiver, double watts, double dt) {
  if (&pot == &receiver || pot.apparatus_mode < reflux || pot.apparatus_mode > distill_frac ||
      !(watts >= 0 && watts <= 1e9) || !(dt >= 0 && dt <= 1e9) || pot.sealed || !isfinite(pot.temp) ||
      pot.capacity <= 0)
    throw invalid_argument("distillation setup");
  Vessel src = pot, dst = receiver;
  auto batch = volatilePool(src);
  if (batch.empty() || liquidVolume(src) <= 1e-12)
    throw invalid_argument("no volatile liquid");
  const int plates = src.apparatus_mode == distill_frac ? 7 : 1;
  double heat = watts * dt, initial = 0;
  for (const auto &item : batch)
    initial += item.c.moles;
  Distillation result{src.temp, 0};
  // Rayleigh differential cuts. Limit each to 2% of the current pot and
  // recompute vapor pressure and relative volatility after each withdrawal.
  for (int i = 0; i < 2048; ++i) {
    double total = 0;
    for (const auto &item : batch)
      total += item.c.moles;
    if (total <= max(1e-14, initial * 1e-12))
      break;
    const double bp = bubble(batch, src.pressure_atm);
    if ((bp - src.temp) * src.capacity >= heat) {
      src.temp += heat / src.capacity;
      if (!result.distilled_ml)
        result.head_temp_c = src.temp;
      break;
    }
    heat -= (bp - src.temp) * src.capacity;
    src.temp = bp;
    result.head_temp_c = bp;
    src.mist = 1;
    if (src.apparatus_mode == reflux)
      break; // ideal return condenser
    vaporComposition(batch, bp, plates);
    if (plates > 1)
      result.head_temp_c = bubble(batch, src.pressure_atm, true);
    double latent = 0, cut = .02 * total;
    for (const auto &item : batch) {
      latent += item.vapor * item.fluid.vaporization_j_mol;
      if (item.vapor > 0)
        cut = min(cut, item.c.moles / item.vapor);
    }
    cut = min(cut, heat / latent);
    if (cut <= 1e-16)
      break;
    double capacity = 0, ml = 0, homogeneous = 0;
    for (auto &item : batch) {
      const double n = min(item.c.moles, cut * item.vapor);
      if (n <= 0)
        continue;
      transfer(src, dst, item.c, n);
      item.c.moles -= n;
      capacity += n * item.mass * (item.water ? 4.18 : 2.5);
      ml += n * item.ml_per_mol;
      if (!item.separate)
        homogeneous += n * item.ml_per_mol;
    }
    capacity = min(max(0., src.capacity - 12.), capacity);
    src.capacity -= capacity;
    heatCapacity(dst, min(25., result.head_temp_c), capacity);
    // Preserve the nominal liquid volume even for a dissolved product whose
    // molar volume was estimated. The receiver records the actual cut.
    const double moved_l = min(homogeneous * .001, src.aqueous);
    ml -= homogeneous - 1000 * moved_l;
    src.aqueous -= moved_l;
    dst.aqueous += moved_l;
    dst.blind |= src.blind;
    result.distilled_ml += ml;
    heat -= cut * latent;
    if (heat <= 1e-10)
      break;
  }
  if (result.distilled_ml > 0)
    src.record("liquid -> vapor -> condensate");
  validate(src);
  validate(dst);
  pot = move(src);
  receiver = move(dst);
  return result;
}
} // namespace chem
