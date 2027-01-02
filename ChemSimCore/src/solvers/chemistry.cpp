#include "solvers/chemistry.hpp"
#include "organic/organic_rewriter.hpp"
#include "solvers/condition_kinetics.hpp"
#include "solvers/acid_base.hpp"
#include "solvers/equilibrium_solver.hpp"
#include "solvers/redox_engine.hpp"
#include <cmath>
#include <stdexcept>

using namespace std;
namespace chem {
void Chemistry::emit(double x, int flags, RGB rgb) {
  if (x <= 0)
    return;
  v.gas += x;
  v.hazard |= flags;
  if (rgb != white || v.plume == RGB{})
    v.plume = rgb;
}
void Chemistry::run(double dt) {
  if (!v.aqueous)
    runSpecials(v, Stage::dry, dt);
  if (v.aqueous <= 0) {
    organic::reactOrganic(v, dt);
    return;
  }
  runSpecials(v, Stage::hydration, dt);
  const double neutralized = runSpecials(v, Stage::neutralization, dt);
  runSpecials(v, Stage::buffering, dt);
  runSpecials(v, Stage::dissolution, dt);
  // Bound iodine is exchangeable. Redox sees one common pool, then
  // starch binding and partitioning restore the measured phases.
  const double bound = v.get("starchI"), extracted = v.get("Iorg");
  if (bound || extracted) {
    n("I2") += bound + extracted;
    n("starch") += bound;
    n("starchI") = n("Iorg") = 0;
  }
  runSpecials(v, Stage::assay, dt);
  organic::reactOrganic(v, dt);
  // Only water released by dehydration can draw down this hydration
  // budget. A catalyst may retain its full analytical concentration.
  const double water = v.get("H2O");
  runSpecials(v, Stage::dehydration, dt);
  const double hydrated = min(v.dilution, max(0., v.get("H2O") - water));
  v.temp += hydrated * 90000 / v.capacity;
  v.dilution -= hydrated;
  runSpecials(v, Stage::silver, dt);
  if (!equilibrate(v).converged)
    throw runtime_error("aqueous equilibrium failed");
  runRedox(v, dt);
  partitionIodine(bound, extracted);
  runSpecials(v, Stage::decomposition, dt);
  runSpecials(v, Stage::peroxide, dt);
  if (!equilibrate(v).converged)
    throw runtime_error("product equilibrium failed");
  runSpecials(v, Stage::dry, dt);
  if (v.get("mirror") > 0)
    v.milestones |= CHEM_SILVER_MIRROR;
  if (neutralized > 0) {
    const double ph = -log10(hydrogen(v));
    if (ph >= 6.9 && ph <= 7.1)
      v.milestones |= CHEM_PRECISE_NEUTRALIZATION;
  }
}

} // namespace chem
