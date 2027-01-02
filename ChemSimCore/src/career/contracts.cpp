#include "career/contracts.hpp"
#include "api/api_support.hpp"
#include "optics/spectroscopy.hpp"
#include <tuple>
#include <json.hpp>

using namespace std;
using namespace chem;
using Json = nlohmann::json;
void chem::prepareSample(const ChemLabSim &sim, Vessel &sample, const Contract &c) {
  // The client receives an already prepared standard. Subsequent additions
  // by the player still use this vessel's timed glucose dissolution model.
  const bool gradual = sample.gradual_glucose;
  sample.gradual_glucose = false;
  for (const auto &[key, ml] : c.setup) {
    if (!valid(ml) || !ml) throw invalid_argument("invalid setup volume");
    dose(sim, sample, key, ml, true);
  }
  for (const auto &[key, grams] : c.setup_g) {
    if (!valid(grams) || !grams || sim.catalog.at(key).fraction)
      throw invalid_argument("invalid setup powder");
    dose(sim, sample, key, grams, false);
  }
  sample.gradual_glucose = gradual;
}
int32_t chemsim_contract_list_json_utf8(const ChemLabSim *s, char *buf,
                                        size_t size) try {
  if (!s)
    return 1;
  Json list = Json::array();
  vector<const decltype(ChemCatalog::contracts)::value_type *> rows;
  rows.reserve(s->contracts.size());
  for (const auto &row : s->contracts) rows.push_back(&row);
  sort(rows.begin(), rows.end(), [](const auto *a, const auto *b) {
    const auto &x = a->second, &y = b->second;
    return tie(x.chapter, x.unlock, x.order) < tie(y.chapter, y.unlock, y.order);
  });
  for (const auto *row : rows) {
    const auto &[id, c] = *row;
    Json entry = {{"id", id}, {"type", c.type}, {"title", c.title},{"chapter",c.chapter},{"unlock",c.unlock},{"required",c.required},{"multi",c.multi}};
    if (!c.reagents.empty()) entry["reagents"]=c.reagents;
    if (c.indicator) entry["indicator"]=c.indicator;
    if (c.type == "synthesis") {
      entry["target"] = c.target;
      if (c.molarity) entry["target_molar"] = c.molarity;
      if (c.target_distillate_ml) entry["target_distillate_ml"] = c.target_distillate_ml;
      if (c.requires_collection) entry["requires_collection"] = true;
      if (c.yield_tolerance) entry["yield_tolerance"] = c.yield_tolerance;
      if (c.requires_milling) entry["requires_milling"] = true;
      entry["target_moles"] = c.goal;
      entry["min_purity"] = c.purity;
      if (!c.ph.empty())
        entry["ph_range"] = c.ph;
    }
    list.push_back(entry);
  }
  return writeText(list.dump(), buf, size);
} catch (...) {
  return 1;
}

int32_t chemsim_career_start(ChemLabSim *s, int32_t id, const char *key,
                               int32_t completed, int32_t replay, int32_t forensic) try {
  if (!s || !key || completed<0 || (replay!=0 && replay!=1) || (forensic!=0 && forensic!=1)) return 1;
  const auto& job=s->contracts.at(key);
  if ((job.type=="forensic")!=bool(forensic) || (!replay && completed<job.unlock)) return 1;
  return chemsim_contract_setup_vessel(s,id,key);
} catch (...) { return 1; }

int32_t chemsim_contract_setup_vessel(ChemLabSim *s, int32_t id,
                                      const char *key) try {
  if (!s || !key || id < 0)
    return 1;
  const auto &c = s->contracts.at(key);
  Vessel v = emptyVessel(*s, id);
  v.contract = key;
  v.indicator=c.indicator;
  prepareSample(*s, v, c);
  s->vessels.insert_or_assign(id, std::move(v));
  return 0;
} catch (...) {
  return 1;
}

int32_t chemsim_contract_evaluate(const ChemLabSim *s, int32_t id,
                                  const char *key, const char *guess,
                                  double *score, char *buf, size_t size) {
  return chemsim_contract_evaluate_details(s, id, key, guess, score, buf, size, nullptr);
}

static std::pair<double,double> productAmounts(const auto& v, const auto& c) {
    // Dissolved NaCl is represented by paired spectator ions.
    bool salt = c.target == "NaCl";
    double made =
        salt ? min(v.get("Na"), v.get("Cl")) : v.get(c.target.c_str());
    double impurity = 0;
    for (auto [k, n] : v.mol) {
      if (k == "H2O" || k == c.target ||
          find(c.spectators.begin(), c.spectators.end(), k) !=
              c.spectators.end())
        continue;
      impurity += salt && (k == "Na" || k == "Cl") ? n - made : n;
    }
    for (const auto& [_,p]:v.products) impurity+=p.moles;
    for (const auto &[dryId, amount] : v.dry) impurity += amount;
    return {made,impurity};
}

int32_t chemsim_contract_assay(const ChemLabSim *s, int32_t id, const char *key,
                                double *grams, double *goal_grams, double *molar,
                                double *goal_molar, double *impurity_mmol) try {
  if (!s || !key || !grams || !goal_grams || !molar || !goal_molar || !impurity_mmol)
    return 1;
  const auto &v = s->vessels.at(id);
  const auto &c = s->contracts.at(key);
  if (v.contract != key || c.type != "synthesis") return 1;
  const auto [made, impurity] = productAmounts(v,c);
  // Formula mass of the precipitate, ion pair or complex, in g/mol.
  const double mass = c.target == "calcite" ? s->catalog.at("calcium-carbonate").mass :
                      c.target == "glucose" ? s->catalog.at("glucose").mass :
                      c.target == "PbI2" ? 461.01 : c.target == "NaCl" ? 58.44 :
                      c.target == "ammine" ? 131.67 : c.mass;
  if (!mass) return 1;
  *grams = made * mass;
  *goal_grams = c.goal * mass;
  *molar = v.aqueous > 0 && c.target != "PbI2" && c.target != "calcite" ? made / v.aqueous : -1.;
  *goal_molar = c.molarity;
  *impurity_mmol = impurity * 1000.;
  return 0;
} catch (...) { return 1; }

static int32_t evaluateContract(const ChemLabSim *s, int32_t id,
                                  const char *key, const char *guess,
                                  double *score, char *buf, size_t size,
                                  double *out_purity, ChemContractGrade &grade) try {
  if (!s || !key || !score)
    return 1;
  const auto &v = s->vessels.at(id);
  if (v.contract != key)
    return 1;
  const auto &c = s->contracts.at(key);
  auto criterion = [&](uint32_t bit, bool pass) {
    grade.applicable |= bit;
    if (pass) grade.passed |= bit;
  };
  double result = 0, purity = 0;
  string feedback;
  if (c.type == "forensic") {
    if (!guess)
      return 1;
    if (c.multi) {
      ChemEndlessGrade g{};
      if (identify(c.answers,guess,g) && g.exact) result=100;
    } else {
      const auto answer = ionKey(guess);
      if (!answer.empty() && any_of(c.answers.begin(), c.answers.end(),
          [&](const auto &a) { return ionKey(a) == answer; })) result=100;
    }
    if ((v.evidence & c.required)!=c.required) result=0;
    criterion(CHEM_IDENTIFICATION, result == 100);
    feedback = result ? "Correct identification." : "Check the sample again.";
  } else {
    const auto [made, impurity] = productAmounts(v,c);
    purity = made ? made / (made + impurity) : 0;
    double yield = min(1., made / c.goal);
    // Allow equilibrium-limited yield only where the catalog specifies it.
    // Keep the measured yield in feedback and enforce the full purity floor.
    const double credited = yield + 1e-12 >= 1. - c.yield_tolerance ? 1. : yield;
    grade.delta_mmol = (made - c.goal) * 1000;
    grade.delta_purity_pct = (purity - c.purity) * 100;
    criterion(CHEM_PURITY, purity >= c.purity);
    criterion(CHEM_AMOUNT, c.molarity ? abs(made / c.goal - 1) <= .002 : credited >= 1.);
    result = 100 * credited * min(1., purity / c.purity);
    if (c.molarity) {
      // A standard must meet both the specified amount and concentration.
      const double actual = v.aqueous ? made / v.aqueous : 0;
      grade.delta_molar = actual - c.molarity;
      criterion(CHEM_MOLARITY, abs(actual / c.molarity - 1) <= .002);
      const double error = max(abs(actual / c.molarity - 1), abs(made / c.goal - 1));
      result = 100 * (error <= .002 ? 1. : max(0., 1. - error)) * min(1., purity / c.purity);
    }
    if (c.requires_milling) criterion(CHEM_MILLING, v.milled_total_mol+1e-12 >= c.goal*.998);
    if (c.requires_milling && !(grade.passed & CHEM_MILLING))
      result = min(result,95.*v.milled_total_mol/c.goal);
    if (c.target_distillate_ml>0) {
      double error = abs(v.recovered_ml/c.target_distillate_ml-1);
      grade.delta_ml = v.recovered_ml - c.target_distillate_ml;
      criterion(CHEM_DISTILLATE, error <= .002);
      result = min(result,100.*(error<=.002 ? 1. : max(0.,1.-error)));
    }
    if (c.requires_collection) criterion(CHEM_COLLECTION, v.collected);
    if (c.requires_collection && !v.collected) result = min(95.,result);
    feedback = "Yield " + to_string(100 * yield) + "%, purity " +
               to_string(100 * purity) + "%.";
    if (!c.ph.empty()) {
      double ph = snapshot(*s, v).ph;
      grade.delta_ph = ph - std::clamp(ph, c.ph[0], c.ph[1]);
      criterion(CHEM_PH_RANGE, grade.delta_ph == 0);
      if (!(grade.passed & CHEM_PH_RANGE)) {
        result = 0;
        feedback += " Outside target pH.";
      }
    }
  }
  if (writeText(feedback, buf, size))
    return 1;
  if (out_purity) *out_purity = purity;
  *score = result;
  return 0;
} catch (...) {
  return 1;
}

int32_t chemsim_contract_evaluate_details(const ChemLabSim *s, int32_t id,
    const char *key, const char *guess, double *score, char *buf, size_t size,
    double *out_purity) {
  ChemContractGrade grade{};
  return evaluateContract(s,id,key,guess,score,buf,size,out_purity,grade);
}

int32_t chemsim_contract_grade(const ChemLabSim *s, int32_t id, const char *key,
                               const char *guess, int32_t incident, ChemContractGrade *out) {
  if (!out) return 1;
  ChemContractGrade grade{};
  char feedback[512]{};
  if (evaluateContract(s,id,key,guess,&grade.score,feedback,sizeof feedback,&grade.purity,grade))
    return 1;
  grade.safety_points = incident ? 0 : 25;
  *out = grade;
  return 0;
}
