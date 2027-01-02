#include "catalog/catalog_loader.hpp"
#include "api/api_support.hpp"
#include "career/contracts.hpp"
#include "catalog_defaults.hpp"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <json.hpp>
#include <set>

using namespace std;
namespace chem {
namespace {
using Json = nlohmann::json;
using Path = filesystem::path;

// File loads may override individual rows by ID. With no directory the
// memory constructor never even probes for optional files.
Json table(const Path* dir, const char* file, const char* embedded) {
  Json rows = Json::parse(embedded);
  if (!dir) return rows;
  const auto path = *dir / file;
  if (!filesystem::exists(path)) return rows;
  ifstream stream(path);
  auto extra = Json::parse(stream);
  if (!extra.is_array()) throw invalid_argument(file);
  set<string> seen;
  for (auto& item : extra) {
    auto id = item.at("id").get<string>();
    if (id.empty() || !seen.insert(id).second) throw invalid_argument(file);
    const auto pos = find_if(rows.begin(),rows.end(),[&](const auto& a){return a.at("id")==id;});
    if (pos == rows.end()) rows.push_back(std::move(item));
    else pos->update(item);
  }
  return rows;
}

void loadSpecies(ChemCatalog& catalog, const Path* dir) {
  static const map<string,Phase> phases{
    {"aqueous",Phase::aqueous},{"solid",Phase::solid},{"organic",Phase::organic},
    {"gas",Phase::gas},{"marker",Phase::marker}};
  auto rows = table(dir,"species.json",defaults::species);
  for (const auto& item : table(dir,"organic.json",defaults::organic)) {
    const auto& id = item.at("id");
    auto pos = find_if(rows.begin(),rows.end(),[&](const auto& a){ return a.at("id")==id; });
    if (pos==rows.end()) throw invalid_argument("unknown organic species");
    (*pos)["smiles"] = item.at("smiles");
  }
  for (const auto& row : rows) {
    Species s;
    s.name = row.at("id");
    s.formula = row.at("formula");
    s.label = row.value("label",s.name);
    s.phase = phases.at(row.value("phase",string("aqueous")));
    s.smiles = row.value("smiles",string{});
    s.atoms = SpeciesRegistry::elements(s.formula);
    s.charge = row.at("charge").get<int>();
    const int sign = row.value("sign",1);
    if ((sign!=1 && !(s.phase==Phase::marker && sign==-1)) || s.charge < -16 || s.charge > 16)
      throw invalid_argument("species charge");
    s.charge *= sign;
    for (auto& [_,k] : s.atoms) k*=sign;
    s.dHf_298 = row.value("dHf_298",0.);
    s.mass = row.value("mass",0.);
    s.density = row.value("density",0.);
    s.henry_cp = row.value("henry_cp",0.);
    s.henry_temp = row.value("henry_temp",0.);
    s.hydrolysis = row.value("hydrolysis",0.);
    s.pKa = row.value("pKa",vector<double>{});
    if (!valid(s.mass) || !valid(s.density) || !valid(s.henry_cp) || !valid(s.hydrolysis) ||
        s.pKa.size()>8 || any_of(s.pKa.begin(),s.pKa.end(),[](double p){return abs(p)>80;}))
      throw invalid_argument("species properties");
    if (auto o=catalog.optics.find(s.name); o!=catalog.optics.end()) s.optics=o->second;
    catalog.species.append(std::move(s),row.value("aliases",vector<string>{}));
  }
}
void loadReactions(const SpeciesRegistry& registry, const Json& rows, vector<ReactionRecord>& dest) {
  for (const auto& row : rows) {
    ReactionRecord rule;
    rule.id = row.at("id");
    for (const auto& [key,val] : row.at("terms").items()) {
      if (!val.is_number_integer()) throw invalid_argument("nonintegral coefficient");
      rule.terms.push_back({registry.require(key),val.get<int>()});
    }
    rule.electrons = row.value("electrons",0);
    rule.ksp = row.value("ksp",0.);
    rule.E0_298 = row.value("E0_298",0.);
    rule.heat = row.value("heat",0.);
    registry.validate(rule.id,rule.terms,rule.electrons);
    dest.push_back(std::move(rule));
  }
}

// Reagents are analytical pools. Missing/excess H in a pool represents
// protonation (e.g. NaHCO3 vs Na2CO3). Charge fixes the proton offset
// uniquely, so an incorrect charge or an atom mismatch still fails.
void validateReagent(const SpeciesRegistry& registry, Reagent& r) {
  FormulaBalance sum;
  for (const auto& key : r.species) {
    auto id = registry.require(key);
    r.ids.push_back(id);
    sum.add(registry[id],1);
  }
  sum.add(registry[registry.require("H")],-sum.charge);
  for (auto& [atom,k] : SpeciesRegistry::elements(r.formula)) sum.atoms[atom]-=k;
  if (!sum.balanced()) throw invalid_argument("unbalanced reagent "+r.formula);
}
void loadContracts(ChemCatalog& catalog, const ChemLabSim& sim, const Json &data) {
  size_t order = 0;
  for (const auto &row : data)
    try {
      Contract c;
      c.order = order++;
      auto id = row.at("id").get<string>();
      row.at("type").get_to(c.type);
      c.chapter=row.value("chapter",1);
      c.unlock=row.value("unlock",0);
      c.multi=row.value("multi",false);
      c.required=row.value("required",0u);
      c.indicator=row.value("indicator",0);
      if (c.indicator<0 || c.indicator>4) continue;
      c.reagents=row.value("reagents","");
      c.mass=row.value("mass",0.);
      c.test_product=row.value("test_product","");
      if (c.chapter<1 || c.chapter>5) continue;
      row.at("title").get_to(c.title);
      row.at("setup_ml").get_to(c.setup);
      if (row.contains("setup_g")) row.at("setup_g").get_to(c.setup_g);
      if (id.empty() || c.setup.empty())
        continue;
      Vessel sample(sim.registry);
      prepareSample(sim, sample, c);
      if (c.type == "forensic") {
        row.at("answers").get_to(c.answers);
        if (c.answers.empty())
          continue;
      } else if (c.type == "synthesis") {
        row.at("target").get_to(c.target);
        row.at("target_moles").get_to(c.goal);
        row.at("min_purity").get_to(c.purity);
        c.molarity = row.value("target_molar", 0.);
        c.requires_collection = row.value("requires_collection", false);
        c.requires_milling = row.value("requires_milling", false);
        if (c.requires_milling && c.target!="glucose") continue;
        c.target_distillate_ml = row.value("target_distillate_ml",0.);
        if (c.molarity < 0 || !valid(c.target_distillate_ml)) continue;
        c.yield_tolerance = row.value("yield_tolerance", 0.);
        if (c.yield_tolerance < 0 || c.yield_tolerance > .05)
          continue;
        row.at("spectators").get_to(c.spectators);
        if (c.goal <= 0 || c.purity <= 0 || c.purity > 1)
          continue;
        if (row.contains("ph_range")) {
          row.at("ph_range").get_to(c.ph);
          if (c.ph.size() != 2 || c.ph[0] > c.ph[1])
            continue;
        }
      } else
        continue;
      catalog.contracts.emplace(id, std::move(c));
    } catch (const exception &) {
      // A bad optional career entry must not disable the sandbox.
      continue;
    }
}

shared_ptr<const ChemCatalog> build(Json data, const Json& contracts, const Path* dir) {
  if (!data.is_array() || !contracts.is_array()) return nullptr;
  auto catalog = make_shared<ChemCatalog>();
  Json supplies=Json::array();
  for (auto &item : data) {
    Reagent r{item.at("formula"), item.at("molar_mass"), item.at("density"),
              item.at("mass_fraction"), item.at("species")};
    const string container=item.at("container"), phase=item.at("phase");
    const bool jar=container=="powder" || container=="alkali";
    if ((!jar && container!="clear" && container!="amber") ||
        jar!=(phase=="solid") || jar!=(r.fraction==0) ||
        (!jar && phase!="solution" && phase!="liquid") ||
        item.contains("supplied_phase") || item.contains("stock_molar")) return nullptr;
    r.solubility_g_l=item.value("solubility_g_l",0.);
    if (!valid(r.solubility_g_l) || (r.solubility_g_l && (!jar || r.species.size()!=1))) return nullptr;
    for (const auto &symbol : item.at("ghs")) {
      if (symbol=="toxic") r.dry_hazards |= CHEM_TOXIC;
      if (symbol=="oxidizer") r.dry_hazards |= CHEM_OXIDIZER;
      if (symbol=="corrosion") r.dry_hazards |= CHEM_CORROSIVE;
      if (symbol=="flame") r.dry_hazards |= CHEM_FLAMMABLE;
    }
    const auto tint=item.value("stock_rgb",std::string("FFFFFF"));
    if (tint.size()!=6 || !all_of(tint.begin(),tint.end(),[](unsigned char ch){return isxdigit(ch);})) return nullptr;
    for (size_t i=0; i<3; ++i) {
      const double c = stoi(tint.substr(2*i,2),nullptr,16)/255.;
      r.solid_rgb[i] = static_cast<float>(c<=.04045 ? c/12.92 : pow((c+.055)/1.055,2.4));
    }
    supplies.push_back({{"stock_rgb",tint},{"id",item.at("id")},{"formula",r.formula},
        {"container",container},{"phase",phase},{"molar",0.}});
    for (auto field : {"optics","products"}) {
      if (!item.contains(field)) continue;
      for (auto &[key,value] : item.at(field).items()) {
        OpticalSpecies optical{};
        value.at(0).get_to(optical.rgb);
        for (const auto& band : value.at(1)) {
          Band b{band.at(0),band.at(1),band.at(2)};
          if (b.sigma<=0 || b.epsilon<0) return nullptr;
          optical.bands.push_back(b);
        }
        catalog->optics.emplace(key,std::move(optical));
      }
    }
    if (r.mass <= 0 || r.density <= 0 || r.fraction < 0 || r.fraction > 1 ||
        r.species.empty())
      return nullptr;
    if (!catalog->reagents.emplace(item.at("id").get<string>(), r).second)
      return nullptr;
    catalog->reagents.emplace(r.formula, r);
  }
  for (auto [alias, name] : {pair{"aluminium-chloride", "AlCl3"},
                             {"iron-chloride", "FeCl3"},
                             {"iron-sulfate", "FeSO4"},
                             {"ferrous-sulfate", "FeSO4"},
                             {"copper-ii-sulfate", "CuSO4"},
                             {"organic-lab-glucose", "glucose"},
                             {"organic-lab-ethanol", "ethanol"},
                             {"organic-lab-acetic-acid", "acetic-acid"}})
    if (catalog->reagents.contains(name)) catalog->reagents.emplace(alias, catalog->reagents.at(name));
  catalog->supplies=supplies.dump();

  loadSpecies(*catalog,dir);
  for (auto& [_,reagent] : catalog->reagents) validateReagent(catalog->species,reagent);
  loadReactions(catalog->species,table(dir,"equilibria.json",defaults::equilibria),catalog->equilibria);
  loadReactions(catalog->species,table(dir,"redox_half_reactions.json",defaults::redox_half_reactions),catalog->redox);
  loadReactions(catalog->species,table(dir,"reactions_unified.json",defaults::reactions_unified),catalog->reactions);
  loadContracts(*catalog,ChemLabSim(catalog),contracts);
  return catalog;
}
} // namespace

shared_ptr<const ChemCatalog> catalogFromMemory(const char* reagents,const char* contracts) {
  if (!reagents || !contracts) return {};
  return build(Json::parse(reagents), Json::parse(contracts), nullptr);
}
shared_ptr<const ChemCatalog> catalogFromDirectory(const char* dir) {
  if (!dir) return {};
  const Path path(u8string(dir,dir+strlen(dir)));
  ifstream file(path/"reagents.json"), career(path/"contracts.json");
  auto jobs=Json::parse(career,nullptr,false);
  return build(Json::parse(file),jobs.is_array()?jobs:Json::array(),&path);
}
} // namespace chem
