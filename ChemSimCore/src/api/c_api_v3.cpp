#include "api/api_support.hpp"
#include "optics/organic_spectroscopy.hpp"
#include "solvers/separation.hpp"
#include "catalog_defaults.hpp"
#include <json.hpp>
#include <set>

using namespace std;
namespace {
using Json = nlohmann::json;
using namespace chem::organic;
static_assert(int(chem::open) == CHEM_APPARATUS_OPEN && int(chem::reflux) == CHEM_APPARATUS_REFLUX &&
              int(chem::distill_simple) == CHEM_APPARATUS_DISTILL_SIMPLE &&
              int(chem::distill_frac) == CHEM_APPARATUS_DISTILL_FRAC);
static_assert(int(chem::air) == CHEM_ATMOSPHERE_AIR && int(chem::nitrogen) == CHEM_ATMOSPHERE_NITROGEN &&
              int(chem::argon) == CHEM_ATMOSPHERE_ARGON);
static_assert(int(unmodified) == CHEM_TLC_NONE && int(acidic) == CHEM_TLC_ACIDIC &&
              int(basic) == CHEM_TLC_BASIC);
static_assert(sizeof(ChemVesselVisualSnapshot) == 160);

Json peakList(const vector<IRPeak> &peaks) {
  auto list = Json::array();
  for (const auto &p : peaks)
    list.push_back({{"cm_1", p.wavenumber},
                    {"fwhm_cm_1", p.fwhm},
                    {"absorbance", p.absorbance},
                    {"assignment", p.assignment}});
  return list;
}
double boilingPoint(const Molecule &m) {
  // This entry point has no simulator. Reuse the same embedded catalog as
  // the UFS constructor and build its canonical index just once.
  static const auto known = [] {
    map<string, double, less<>> values;
    for (const auto &row : Json::parse(chem::defaults::organic))
      if (row.contains("bp_c"))
        values.emplace(canonicalSmiles(parseSmiles(row.at("smiles").get<string>())),
                       row.at("bp_c").get<double>());
    return values;
  }();
  auto it = known.find(m.canonical);
  return it == known.end() ? m.bp_c : it->second;
}
Json describe(const Molecule &m) {
  auto sites = Json::array(), groups = Json::array(), stereo = Json::array(), rings = Json::array();
  set<Group> seen;
  for (const auto &site : m.sites) {
    const string name(groupName(site.group));
    if (seen.insert(site.group).second)
      groups.push_back(name);
    Json entry = {{"group", name},
                  {"atom", site.center},
                  {"ring_size", site.ring_size},
                  {"conjugated", site.conjugated}};
    if (site.partner != none)
      entry["partner"] = site.partner;
    if (site.extra != none)
      entry["extra"] = site.extra;
    sites.push_back(move(entry));
  }
  for (auto s : m.stereo) {
    Json entry = {{"atom", s.atom}, {"descriptor", string(1, s.descriptor)}};
    if (s.other != none)
      entry["other"] = s.other;
    stereo.push_back(move(entry));
  }
  for (auto &ring : m.rings)
    rings.push_back({{"size", ring.size}, {"aromatic", ring.aromatic}});
  return {{"canonical_smiles", m.canonical},
          {"formula", m.formula},
          {"charge", m.charge},
          {"molar_mass", m.mass},
          {"logP", m.logP},
          {"bp_c", boilingPoint(m)},
          {"groups", move(groups)},
          {"sites", move(sites)},
          {"rings", move(rings)},
          {"stereo", move(stereo)},
          {"ir_peaks", peakList(infraredPeaks(m))}};
}
void clearText(char *out, size_t size) {
  if (out && size)
    *out = 0;
}
} // namespace

int32_t chemsim_vessel_set_conditions(ChemLabSim *sim, int32_t id, int32_t mode, int32_t atmosphere,
                                      double pressure, int32_t uv) try {
  if (!sim || id < 0 || mode < CHEM_APPARATUS_OPEN || mode > CHEM_APPARATUS_DISTILL_FRAC ||
      atmosphere < CHEM_ATMOSPHERE_AIR || atmosphere > CHEM_ATMOSPHERE_ARGON ||
      !(pressure > 0 && pressure <= 100) || (uv != 0 && uv != 1))
    return 1;
  auto &v = sim->vessels.at(id);
  v.apparatus_mode = mode;
  v.atmosphere = atmosphere;
  v.pressure_atm = pressure;
  v.uv_light = uv != 0;
  return 0;
} catch (...) {
  return 1;
}
int32_t chemsim_vessel_get_conditions(const ChemLabSim *sim, int32_t id, int32_t *mode, int32_t *atmosphere,
                                      double *pressure, int32_t *uv) try {
  if (!sim || id < 0 || !mode || !atmosphere || !pressure || !uv)
    return 1;
  const auto &v = sim->vessels.at(id);
  *mode = v.apparatus_mode;
  *atmosphere = v.atmosphere;
  *pressure = v.pressure_atm;
  *uv = v.uv_light;
  return 0;
} catch (...) {
  return 1;
}

int32_t chemsim_vessel_get_ir_spectrum(const ChemLabSim *sim, int32_t id, int32_t bins, float *out,
                                       char *json, size_t size) try {
  clearText(json, size);
  if (!sim || id < 0 || !out || bins < 2 || bins > 65536 || (!json && size) || (json && !size))
    return 1;
  const auto peaks = chem::organic::mixturePeaks(sim->vessels.at(id));
  vector<double> samples(static_cast<size_t>(bins));
  chem::organic::infraredSpectrum(peaks, samples);
  if (json && chem::writeText(peakList(peaks).dump(), json, size))
    return 1;
  transform(samples.begin(), samples.end(), out, [](double d) { return float(d); });
  return 0;
} catch (...) {
  return 1;
}
int32_t chemsim_vessel_run_tlc(const ChemLabSim *sim, int32_t id, double fraction, int32_t modifier,
                               char *out, size_t size) try {
  clearText(out, size);
  if (!sim || id < 0 || !out || !size)
    return 1;
  auto spots = Json::array();
  for (const auto &spot : chem::organic::runTLC(sim->vessels.at(id), fraction, modifier)) {
    spots.push_back({{"id", spot.id},
                     {"canonical_smiles", spot.canonical},
                     {"rf", spot.rf},
                     {"mole_fraction", spot.fraction},
                     {"uv_active", spot.uv_active},
                     {"i2_stain", spot.iodine},
                     {"kmno4_stain", spot.kmno4},
                     {"tailing", spot.tailing}});
  }
  return chem::writeText(spots.dump(), out, size);
} catch (...) {
  return 1;
}

int32_t chemsim_vessel_extract_lle(ChemLabSim *sim, int32_t source, int32_t org, int32_t aq,
                                   int32_t *bottom) try {
  if (!sim || source < 0 || org < 0 || aq < 0 || !bottom)
    return 1;
  auto &v = sim->vessels;
  *bottom = chem::extractLLE(v.at(source), v.at(org), v.at(aq)) ? 1 : 0;
  return 0;
} catch (...) {
  return 1;
}
int32_t chemsim_vessel_distill_step(ChemLabSim *sim, int32_t pot, int32_t receiver, double watts, double dt,
                                    double *head, double *ml) try {
  if (!sim || pot < 0 || receiver < 0 || !head || !ml || head == ml)
    return 1;
  auto &v = sim->vessels;
  const auto cut = chem::distillStep(v.at(pot), v.at(receiver), watts, dt);
  *head = cut.head_temp_c;
  *ml = cut.distilled_ml;
  return 0;
} catch (...) {
  return 1;
}
int32_t chemsim_organic_perceive_smiles_json_utf8(const char *smiles, char *out, size_t size) try {
  clearText(out, size);
  if (!smiles || !out || !size)
    return 1;
  size_t n = 0;
  while (n <= 4096 && smiles[n])
    ++n;
  if (n > 4096)
    return 1;
  const auto molecule = chem::organic::perceive(string_view(smiles, n));
  return chem::writeText(describe(molecule).dump(), out, size);
} catch (...) {
  return 1;
}
