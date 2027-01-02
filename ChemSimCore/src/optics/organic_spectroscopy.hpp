#pragma once
#include "organic/organic_rewriter.hpp"

namespace chem::organic {
struct IRPeak {
  double wavenumber, fwhm, absorbance;
  std::string assignment;
};
struct TLCSpot {
  std::string id, canonical;
  double rf, fraction;
  bool uv_active, iodine, kmno4, tailing;
};
enum Modifier { unmodified, acidic, basic };
std::vector<IRPeak> infraredPeaks(const Molecule &);
std::vector<IRPeak> mixturePeaks(const Vessel &);
void infraredSpectrum(std::span<const IRPeak>, std::span<double> transmittance_pct);
TLCSpot predictTLC(const Molecule &, double etoac_fraction, int modifier = unmodified);
std::vector<TLCSpot> runTLC(const Vessel &, double etoac_fraction, int modifier = unmodified);
} // namespace chem::organic
