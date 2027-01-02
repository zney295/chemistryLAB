#include "catalog/catalog_loader.hpp"
#include "api/api_support.hpp"
#include "career/contracts.hpp"
#include "solvers/redox_engine.hpp"
#include "catalog_defaults.hpp"
#include "organic/mol_graph.hpp"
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

unsigned solventClass(const string& name) {
  static const map<string,unsigned> classes{{"POLAR_PROTIC",polar_protic},
    {"POLAR_APROTIC",polar_aprotic},{"NONPOLAR",nonpolar}};
  return classes.at(name);
}
int hazards(const Json& row) {
  static const map<string,int> flags{{"flammable",CHEM_FLAMMABLE},{"toxic",CHEM_TOXIC},
    {"corrosive",CHEM_CORROSIVE},{"oxidizer",CHEM_OXIDIZER},{"hot",CHEM_HOT}};
  int result=0;
  for(const auto& flag:row.value("hazards",vector<string>{})) result|=flags.at(flag);
  return result;
}
void loadPathway(const SpeciesRegistry& registry,const Json& row,Pathway& p) {
  static const map<string,Stage> stages{{"dry",Stage::dry},{"hydration",Stage::hydration},
    {"neutralization",Stage::neutralization},{"dissolution",Stage::dissolution},
    {"buffering",Stage::buffering},{"assay",Stage::assay},
    {"dehydration",Stage::dehydration},{"silver",Stage::silver},
    {"decomposition",Stage::decomposition},{"peroxide",Stage::peroxide},{"organic",Stage::organic}};
  static const map<string,int> modes{{"OPEN",open},{"REFLUX",reflux},
    {"DISTILL_SIMPLE",distill_simple},{"DISTILL_FRAC",distill_frac}};
  p.stage=stages.at(row.value("stage","organic"));
  p.graph_template=row.value("template","");
  if(row.contains("agent")) p.agent=registry.require(row.at("agent").get<string>());
  p.immediate=row.value("immediate",false);
  p.foam=row.value("foam",false);
  p.priority=row.value("priority",0);
  p.sequence=row.value("sequence",0);
  if(p.sequence<0 || (p.stage==Stage::organic && p.sequence))
    throw invalid_argument("invalid reaction sequence");
  p.kinetics={row.value("A",1.),row.value("Ea",0.)};
  if ((p.stage==Stage::organic)!=!p.graph_template.empty() || p.kinetics.A<=0 ||
      p.kinetics.A>1e50 || !valid(p.kinetics.Ea) || abs(p.heat)>1e9)
    throw invalid_argument("invalid kinetic pathway");
  p.hazard=hazards(row);
  auto& c=p.when;
  auto range=[&](const char* key,Interval& iv) {
    if(!row.contains(key))return;
    const auto& a=row.at(key);
    if(!a.is_array() || a.size()!=2) throw invalid_argument("condition interval");
    iv={a[0].get<double>(),a[1].get<double>()};
    if(iv.min>iv.max) throw invalid_argument("empty interval");
  };
  range("temp_c",c.temp_c);range("pressure_atm",c.pressure_atm);range("ph",c.ph);
  for(const auto& type:row.value("solvent_classes",vector<string>{}))
    c.solvent_classes|=solventClass(type);
  for(const auto& name:row.value("apparatus_modes",vector<string>{}))
    c.apparatus_modes|=1u<<modes.at(name);
  if(row.contains("anhydrous")) c.anhydrous=row.at("anhydrous").get<bool>();
  if(row.contains("inert_atmosphere")) c.inert_atmosphere=row.at("inert_atmosphere").get<bool>();
  if(row.contains("uv_light")) c.uv_light=row.at("uv_light").get<bool>();
  for(const auto& name:row.value("any_present",vector<string>{}))
    c.any_present.push_back(registry.require(name));
  for(const auto& catalyst:row.value("catalysts_required",vector<string>{}))
    c.catalysts_required.push_back(registry.require(catalyst));
  auto values=[&](const char* key,auto& dest,bool signed_value) {
    if(!row.contains(key)) return;
    for(const auto& [name,item]:row.at(key).items()) {
      const double x=item.get<double>();
      if(!valid(signed_value?abs(x):x)) throw invalid_argument("condition value");
      dest.emplace_back(registry.require(name),x);
    }
  };
  values("min_eq",c.min_eq,false);
  values("min_molar",c.min_molar,false);
  if (row.contains("bounds")) {
    if (!row.at("bounds").is_array() || p.stage==Stage::organic)
      throw invalid_argument("invalid extent bounds");
    for (const auto& item : row.at("bounds")) {
      ExtentBound b;
      b.molar=item.value("molar",0.);
      b.divisor=item.value("divisor",1.);
      if (!valid(b.molar) || !(b.divisor>=1e-9) || !valid(b.divisor) ||
          !item.at("weights").is_object() || item.at("weights").empty())
        throw invalid_argument("invalid extent bound");
      for(const auto& [name,value]:item.at("weights").items()) {
        const double weight=value.get<double>();
        if (!valid(abs(weight))) throw invalid_argument("invalid extent weight");
        b.weights.emplace_back(registry.require(name),weight);
      }
      p.bounds.push_back(std::move(b));
    }
  }
  values("catalysts_optional",c.catalysts_optional,true);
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
    pos->update(item);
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
    s.protons = row.value("protons",0);
    if (!s.smiles.empty()) {
      auto m=make_shared<const organic::Molecule>(organic::perceive(s.smiles));
      if (m->charge!=s.charge || (s.charge==0 && SpeciesRegistry::elements(m->formula)!=s.atoms))
        throw invalid_argument("graph/formula mismatch "+s.name);
      if (!catalog.organic_ids.emplace(m->canonical,SpeciesId(catalog.species.size())).second)
        throw invalid_argument("duplicate molecular graph");
      if (!s.mass) s.mass=m->mass;
      s.molecule=std::move(m);
    }
    s.hazards=hazards(row);
    s.soluble_organic=row.value("soluble_organic",bool(s.molecule));
    auto& f=s.fluid;
    if(row.contains("solvent_class")) f.solvent_class=solventClass(row.at("solvent_class"));
    f.bp_c=row.value("bp_c",s.molecule?s.molecule->bp_c:0.);
    f.volatile_liquid=row.value("volatile",row.contains("bp_c"));
    f.vaporization_j_mol=row.value("vaporization_j_mol",88*(f.bp_c+273.15));
    if (row.contains("antoine")) {
      row.at("antoine").get_to(f.antoine);
      row.at("antoine_range_c").get_to(f.range_c);
      if(f.antoine[1]<=0 || f.range_c[0]>=f.range_c[1] || f.range_c[0]+f.antoine[2]<=0)
        throw invalid_argument("Antoine data");
    }
    if (f.volatile_liquid && (s.density<=0 || s.mass<=0 || f.vaporization_j_mol<=0 ||
        f.bp_c<=-273.15 || f.bp_c>5000)) throw invalid_argument("fluid properties");
    if (!valid(s.mass) || !valid(s.density) || !valid(s.henry_cp) || !valid(s.hydrolysis) ||
        s.pKa.size()>8 || s.protons<0 || size_t(s.protons)>s.pKa.size() ||
        any_of(s.pKa.begin(),s.pKa.end(),[](double p){return abs(p)>80;}))
      throw invalid_argument("species properties");
    for (size_t i=0;i<s.pKa.size();++i)
      s.log_protonation[i+1]=s.log_protonation[i]+log(10.)*s.pKa[s.pKa.size()-1-i];
    if (auto o=catalog.optics.find(s.name); o!=catalog.optics.end()) s.optics=o->second;
    // Prepared v3 standards can be dosed by ID without adding a new bottle
    // or changing the Full / Demo cabinet enumeration.
    if (row.contains("feed")) {
      const double fraction=row.value("fraction",0.);
      const string key=row.at("feed");
      if (s.mass<=0 || s.density<=0 || fraction<0 || fraction>1 || key.empty() ||
          !catalog.reagents.emplace(key,Reagent{s.formula,s.mass,s.density,fraction,{s.name}}).second)
        throw invalid_argument("invalid prepared standard");
      catalog.reagents.at(key).dry_hazards=s.hazards;
      catalog.reagents.try_emplace(s.formula,catalog.reagents.at(key));
    }
    if(s.molecule && catalog.reagents.contains(s.formula)) {
      const auto& r=catalog.reagents.at(s.formula);
      if(r.species.size()==1 && r.species.front()==s.name)
        catalog.reagents.try_emplace(s.name,r);
    }
    catalog.species.append(std::move(s),row.value("aliases",vector<string>{}));
  }
}
void loadRedox(const SpeciesRegistry& registry,const Json& row,RedoxCouple& rule) {
  rule.electrons=row.at("electrons");
  rule.E0_298=row.at("E0_298");
  rule.dE0_dT=row.at("dE0_dT");
  rule.eta_ox=row.at("eta_ox");
  rule.eta_red=row.at("eta_red");
  rule.Ea=row.at("Ea");
  rule.log10_A=row.at("log10_A");
  rule.diffusion=row.at("diffusion");
  rule.surface_speed=row.value("surface_speed",0.);
  rule.oxidation=row.value("oxidation",true);
  rule.reduction=row.value("reduction",true);
  rule.on_contact=row.value("on_contact",true);
  rule.oxidant=registry.require(row.at("oxidant").get<string>());
  rule.reductant=registry.require(row.at("reductant").get<string>());
  if (row.contains("deposit")) rule.deposit=registry.require(row.at("deposit").get<string>());
  if (row.contains("equations")) row.at("equations").get_to(rule.equations);
  rule.partners=row.value("partners",vector<string>{});
  if (rule.electrons<1 || rule.electrons>24 || abs(rule.E0_298)>10 ||
      abs(rule.dE0_dT)>.1 || !valid(rule.Ea) || abs(rule.log10_A)>40 ||
      !valid(rule.eta_ox) || !valid(rule.eta_red) || !valid(rule.diffusion) ||
      !valid(rule.surface_speed) || rule.diffusion==0)
    throw invalid_argument("bad half reaction "+rule.id);
  if (!row.contains("modifiers")) return;
  for (const auto& item:row.at("modifiers")) {
    using Action=KineticModifier::Action;
    static const map<string,Action> names{{"inhibit",Action::inhibit},{"select",Action::select},
                                          {"passivate",Action::passivate},{"scale",Action::scale}};
    KineticModifier m;
    m.action=names.at(item.at("action"));
    m.partner=item.value("partner","");
    m.min_temp=item.value("min_temp",-273.15);
    m.max_temp=item.value("max_temp",1e9);
    m.scale=item.value("scale",1.);
    if (!valid(m.scale) || m.min_temp>m.max_temp) throw invalid_argument("redox modifier");
    auto bounds=[&](const char* field,auto& dest) {
      if (!item.contains(field)) return;
      for (const auto& [name,value]:item.at(field).items()) {
        if (!valid(value)) throw invalid_argument("redox activity bound");
        dest.emplace_back(registry.require(name),value.get<double>());
      }
    };
    bounds("min_molar",m.min_molar);
    bounds("max_molar",m.max_molar);
    rule.modifiers.push_back(std::move(m));
  }
}

template<class Rule>
void loadReactions(const SpeciesRegistry& registry, const Json& rows, vector<Rule>& dest) {
  for (const auto& row : rows) {
    Rule rule;
    rule.id = row.at("id");
    rule.equation = row.value("equation",string{});
    set<SpeciesId> unique;
    rule.heat=row.value("heat",0.);
    if constexpr (is_same_v<Rule,Pathway>) {
      loadPathway(registry,row,rule);
      if(rule.stage==Stage::organic) {dest.push_back(std::move(rule));continue;}
    }
    for (const auto& [key,val] : row.at("terms").items()) {
      const auto id=registry.require(key);
      if (!val.is_number_integer() || !unique.insert(id).second ||
          val.get<double>() < -10000 || val.get<double>() > 10000)
        throw invalid_argument("invalid stoichiometry");
      rule.terms.push_back({id,val.get<int>()});
    }
    int electrons=0;
    if constexpr (is_same_v<Rule,RedoxCouple>) {
      loadRedox(registry,row,rule);
      electrons=rule.electrons;
    } else if constexpr (is_same_v<Rule,EquilibriumRule>) {
      rule.product=registry.require(rule.id);
      rule.ksp=row.value("ksp",0.);
      rule.log_beta=row.value("log_beta",0.);
      rule.alkaline_log_beta=row.value("alkaline_log_beta",0.);
      rule.endpoint_molar=row.value("endpoint_molar",0.);
      rule.polymorph_group=row.value("polymorph_group","");
      rule.pooled=row.value("pooled",false);
      rule.needs_base=row.value("needs_base",false);
      rule.dlnK_dT=row.value("dlnK_dT",0.);
      rule.max_temp_c=row.value("max_temp_c",1e9);
      if ((rule.ksp>0)==row.contains("log_beta") || !valid(rule.ksp) ||
          abs(rule.log_beta)>100 || abs(rule.dlnK_dT)>1 || !valid(rule.endpoint_molar) ||
          abs(rule.alkaline_log_beta)>100 || rule.terms.size()!=3 || !unique.contains(rule.product) ||
          (rule.ksp>0)!=(registry[rule.product].phase==Phase::solid))
        throw invalid_argument("invalid equilibrium "+rule.id);
      for (auto [id,k]:rule.terms)
        if (id==rule.product ? k!=1 : (k>=0 || k < -32)) throw invalid_argument("equilibrium terms");
    }
    registry.validate(rule.id,rule.terms,electrons);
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
  compileRedoxPairs(*catalog);
  loadReactions(catalog->species,table(dir,"reactions_unified.json",defaults::reactions_unified),catalog->reactions);
  // Sort only once on import. Array order in the JSON cannot change
  // contact sequencing or precedence between analytical budgets.
  auto& paths=catalog->reactions;
  stable_sort(paths.begin(),paths.end(),[](const Pathway& a,const Pathway& b) {
    return tie(a.stage,a.sequence)<tie(b.stage,b.sequence);
  });
  for(size_t i=0;i<paths.size();++i) {
    const auto& p=paths[i];
    if (i && p.stage==paths[i-1].stage && p.sequence==paths[i-1].sequence &&
        (!p.bounds.empty() || !paths[i-1].bounds.empty()))
      throw invalid_argument("shared analytical bound needs an explicit sequence");
    ++catalog->offsets[size_t(p.stage)+1];
  }
  for(size_t i=1;i<catalog->offsets.size();++i)
    catalog->offsets[i]+=catalog->offsets[i-1];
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
