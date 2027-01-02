#include "optics/organic_spectroscopy.hpp"
#include <cmath>
#include <numeric>
#include <stdexcept>

using namespace std;
namespace chem::organic {
vector<IRPeak> infraredPeaks(const Molecule &m) {
  vector<IRPeak> peaks;
  auto band = [&](double wn, double width, double intensity, string assignment) {
    peaks.push_back({wn, width, intensity, move(assignment)});
  };
  bool alkyl_h = false, aromatic_h = false;
  for (int i = 0; i < m.graph.count; ++i) {
    const auto &a = m.graph.atoms[i];
    if (a.z != 6 || !a.hydrogens)
      continue;
    aromatic_h |= a.aromatic;
    alkyl_h |= !a.aromatic && a.degree + a.hydrogens == 4;
  }
  if (alkyl_h) {
    band(2960, 34, .26, "C-H");
    band(2870, 38, .17, "C-H");
    band(1465, 30, .16, "C-H bend");
  }
  if (aromatic_h)
    band(3030, 28, .23, "aromatic C-H");
  for (const auto &s : m.sites) {
    const auto &a = m.graph.atoms[s.center];
    const auto carbonyl = [&](double base, string label) {
      const int shift = (s.conjugated ? -25 : 0) + (s.ring_size == 4 ? 65 : s.ring_size == 5 ? 30 : 0);
      band(base + shift, 24, 1.1, move(label));
    };
    switch (s.group) {
    case Group::Arene:
      band(1600, 25, .32, "aromatic C=C");
      band(1500, 24, .23, "aromatic C=C");
      break;
    case Group::Alkene:
      band(s.conjugated ? 1620 : 1645, 24, .39, "C=C");
      break;
    case Group::Alkyne:
      band(2120, 19, .34, "C#C");
      if (a.hydrogens || m.graph.atoms[s.partner].hydrogens)
        band(3300, 30, .41, "terminal alkyne C-H");
      break;
    case Group::Alcohol:
    case Group::Phenol:
    case Group::Enol:
      if (a.hydrogens)
        band(3350, 340, .78, "O-H");
      band(s.group == Group::Phenol ? 1230 : 1080, 48, .46, "C-O");
      break;
    case Group::Ether:
    case Group::TBS:
    case Group::Epoxide:
      band(1110, 47, .6, "C-O-C");
      break;
    case Group::Aldehyde:
      carbonyl(1730, "aldehyde C=O");
      band(2820, 27, .29, "-CHO");
      band(2720, 24, .26, "-CHO");
      break;
    case Group::Ketone:
      carbonyl(1715, "ketone C=O");
      break;
    case Group::Acid:
      if (m.graph.atoms[s.extra].charge < 0) {
        band(1560, 44, .65, "COO- asymmetric");
        band(1405, 42, .48, "COO- symmetric");
      } else {
        carbonyl(1710, "acid C=O");
        band(2950, 760, .62, "acid O-H");
        band(1260, 40, .44, "C-O");
      }
      break;
    case Group::Ester:
      carbonyl(1740, "ester C=O");
      band(1210, 52, .59, "ester C-O");
      break;
    case Group::Carbamate:
    case Group::Amide:
      carbonyl(s.group == Group::Amide ? 1660 : 1705, "amide C=O");
      if (m.graph.atoms[s.extra].hydrogens)
        band(3290, 95, .53, "amide N-H");
      break;
    case Group::AcylHalide:
      carbonyl(1800, "acyl halide C=O");
      break;
    case Group::Anhydride:
      carbonyl(1815, "anhydride C=O");
      carbonyl(1760, "anhydride C=O");
      break;
    case Group::Amine:
      if (a.hydrogens)
        band(3350, 85, .38, "N-H");
      if (a.hydrogens > 1)
        band(3450, 70, .34, "N-H");
      band(1180, 40, .26, "C-N");
      break;
    case Group::Nitrile:
      band(2250, 20, .72, "C#N");
      break;
    case Group::Nitro:
      band(1540, 32, .78, "NO2");
      band(1350, 32, .72, "NO2");
      break;
    case Group::Thiol:
      band(2560, 40, .22, "S-H");
      break;
    case Group::Sulfoxide:
      band(1050, 44, .72, "S=O");
      break;
    case Group::Sulfone:
      band(1310, 38, .74, "SO2");
      band(1140, 43, .75, "SO2");
      break;
    case Group::AlkylHalide:
    case Group::ArylHalide:
      band(m.graph.atoms[s.partner].z == 9    ? 1150
           : m.graph.atoms[s.partner].z == 17 ? 720
                                              : 570,
           42, .36, "C-X");
      break;
    default:
      break;
    }
  }
  return peaks;
}
vector<IRPeak> mixturePeaks(const Vessel &v) {
  if (v.blind)
    throw invalid_argument("blind vessel");
  auto sample = mixture(v, true);
  double water = v.get("H2O");
  const double total = accumulate(sample.begin(), sample.end(), water,
                                  [](double sum, const Compound &c) { return sum + c.moles; });
  vector<IRPeak> peaks;
  if (total <= 0)
    return peaks;
  if (water > 0) {
    peaks.push_back({3400, 420, .96 * water / total, "water O-H"});
    peaks.push_back({1640, 65, .34 * water / total, "water bend"});
  }
  for (const auto &c : sample)
    for (auto peak : infraredPeaks(*c.molecule)) {
      peak.absorbance *= c.moles / total;
      peaks.push_back(move(peak));
    }
  stable_sort(peaks.begin(), peaks.end(),
              [](const IRPeak &a, const IRPeak &b) { return a.wavenumber > b.wavenumber; });
  return peaks;
}
void infraredSpectrum(span<const IRPeak> peaks, span<double> pct) {
  if (pct.size() < 2 || pct.size() > 65536)
    throw invalid_argument("IR bin count");
  // Equal full widths at half maximum. Absorbances, not transmittances,
  // superpose linearly for the optically independent mixture components.
  for (size_t i = 0; i < pct.size(); ++i) {
    const double wn = 4000. - 3600. * double(i) / double(pct.size() - 1);
    double absorbance = 0;
    for (const auto &p : peaks) {
      const double x = 2 * (wn - p.wavenumber) / p.fwhm;
      const double gaussian = exp2(-x * x), lorentzian = 1 / (1 + x * x);
      absorbance += p.absorbance * (.62 * gaussian + .38 * lorentzian);
    }
    pct[i] = 100 * pow(10., -absorbance);
  }
}
TLCSpot predictTLC(const Molecule &m, double fraction, int modifier) {
  if (!(fraction >= 0 && fraction <= 1) || modifier < unmodified || modifier > basic)
    throw invalid_argument("TLC solvent or modifier");
  // Snyder adsorption model for silica. Convert liquid volume fraction to
  // modifier mole fraction before calculating the mixed eluent strength.
  const double polar = fraction * .902 / 88.106, weak = (1 - fraction) * .659 / 86.178;
  const double x = polar / (polar + weak);
  constexpr double epsilon_hexane = .01, epsilon_etoac = .48, area = 3.6;
  const double strength =
      epsilon_hexane + log10(1 + x * (pow(10., area * (epsilon_etoac - epsilon_hexane)) - 1)) / area;
  double adsorption = 1.02 - .18 * m.logP;
  for (const auto &s : m.sites) {
    switch (s.group) {
    case Group::Acid:
      adsorption += 1.65;
      break;
    case Group::Phenol:
    case Group::Alcohol:
      adsorption += .98;
      break;
    case Group::Amine:
      adsorption += 1.4;
      break;
    case Group::Amide:
    case Group::Sulfoxide:
    case Group::Sulfone:
      adsorption += 1.25;
      break;
    case Group::Ester:
    case Group::Ketone:
    case Group::Aldehyde:
    case Group::Nitrile:
      adsorption += .57;
      break;
    case Group::Ether:
    case Group::Nitro:
    case Group::Carbamate:
      adsorption += .48;
      break;
    default:
      break;
    }
  }
  const bool acid = m.has(Group::Acid), amine = m.has(Group::Amine);
  const bool tail = (acid && modifier != acidic) || (amine && modifier != basic);
  if ((acid && modifier == acidic) || (amine && modifier == basic))
    adsorption -= .6;
  const double log_k = adsorption - strength * (4.65 + .014 * m.graph.count);
  const double rf = 1. / (1 + pow(10., clamp(log_k, -12., 12.)));
  const bool uv = m.has(Group::Arene) || m.has(Group::Conjugated);
  const bool iodine = uv || m.has(Group::Alkene) || m.has(Group::Alkyne) || amine || m.has(Group::Sulfide);
  const bool permanganate = m.has(Group::Alkene) || m.has(Group::Alkyne) || m.has(Group::Alcohol) ||
                            m.has(Group::Aldehyde) || m.has(Group::Phenol) || m.has(Group::Thiol) || amine;
  return {"", m.canonical, rf, 1, uv, iodine, permanganate, tail};
}
vector<TLCSpot> runTLC(const Vessel &v, double fraction, int modifier) {
  if (v.blind || !(fraction >= 0 && fraction <= 1) || modifier < unmodified || modifier > basic)
    throw invalid_argument("TLC");
  vector<TLCSpot> spots;
  double total = 0;
  for (const auto &c : mixture(v)) {
    auto spot = predictTLC(*c.molecule, fraction, modifier);
    spot.id = c.id == no_species ? "smiles:" + spot.canonical : v.mol.registry()[c.id].name;
    spot.fraction = c.moles;
    total += c.moles;
    spots.push_back(move(spot));
  }
  for (auto &spot : spots)
    spot.fraction /= total;
  stable_sort(spots.begin(), spots.end(), [](const TLCSpot &a, const TLCSpot &b) { return a.rf < b.rf; });
  return spots;
}
} // namespace chem::organic
