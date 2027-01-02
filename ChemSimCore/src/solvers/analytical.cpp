#include "solvers/chemistry.hpp"
#include "solvers/thermal_phase.hpp"
#include <cmath>

using namespace std;
namespace chem {
void Chemistry::partitionIodine(double previous, double extracted) {
  if (!v.get("I2"))
    return;
  const double bound = min(v.get("starch"), v.get("I2"));
  n("I2") -= bound;
  n("starch") -= bound;
  n("starchI") = bound;
  const double phase = organicVolume(v) * 80;
  n("Iorg") = v.get("I2") * phase / (v.aqueous + phase);
  n("I2") -= v.get("Iorg");
  if (bound > previous + 1e-14)
    v.record("I2 + (C6H10O5)n -> (C6H10O5)n.I2");
  if (v.get("Iorg") > extracted + 1e-14)
    v.record("I2(aq) <=> I2(org)");
}
} // namespace chem
