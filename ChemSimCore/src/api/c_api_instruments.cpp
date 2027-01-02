#include "api/api_support.hpp"
#include "organic/mol_graph.hpp"
#include "solvers/acid_base.hpp"
#include "solvers/equilibrium_solver.hpp"
#include "optics/spectroscopy.hpp"
#include <json.hpp>

using namespace std;
using namespace chem;
using Json = nlohmann::json;
void chem::recordDrop(Vessel &v,double ml) {
    if (v.titration.empty()) return;
    if (v.titration.size()>=8192) {
      // Keep the baseline and the most recent half at full resolution.
      for (size_t i=1;i<=2048;++i) v.titration[i]=v.titration[2*i];
      v.titration.erase(v.titration.begin()+2049,v.titration.begin()+4097);
    }
    v.titration.push_back({v.titration.back().ml+ml,-log10(hydrogen(v))});
}
static constexpr int scan_start_nm = 380, scan_end_nm = 750;
int32_t chemsim_uvvis_reference_json_utf8(const ChemLabSim *sim,char *buf,size_t size) try {
  if (!sim) return 1;
  Json table=Json::array();
  for (auto key:{"Ni","Cr","dichromate","FeSCN","Co","MnO4","ammine","Cu"}) {
    auto entry=sim->optics.find(key);
    if (entry==sim->optics.end()) continue;
    string line=sim->registry->species[sim->registry->species.require(key)].label;
    bool first = true;
    for (const auto& band : entry->second.bands) {
      line += first ? "   " : " / ";
      first = false;
      // Edge-limited bands are bounds, not a fictitious peak at the edge.
      if (band.nm > scan_end_nm) line += ">";
      if (band.nm < scan_start_nm) line += "<";
      line += to_string(clamp(int(band.nm),scan_start_nm,scan_end_nm));
    }
    table.push_back(line);
  }
  return writeText(table.dump(),buf,size);
} catch (...) { return 1; }

int32_t chemsim_supply_list_json_utf8(const ChemLabSim *sim,char *buf,size_t size) {
  return sim ? writeText(sim->supplies,buf,size) : 1;
}

int32_t chemsim_vessel_get_uvvis_spectrum(const ChemLabSim *sim,int32_t id,int32_t bins,
    float *out,float *peak_nm,float *peak_abs) try {
  if (!sim || bins<2 || bins>65536 || !out || !peak_nm || !peak_abs) return 1;
  const auto& v=sim->vessels.at(id);
  vector<pair<Band,double>> active;
  for (const auto& [name,model]:sim->optics) {
    const double volume=name=="Iorg" ? organicVolume(v) : v.aqueous;
    const double amount=v.get(name.c_str());
    if (volume>0 && amount>0)
      for (const auto& band:model.bands)
        active.emplace_back(band,amount/volume);
  }
  if (v.aqueous && v.indicator) {
    const double ph=-log10(hydrogen(v));
    auto transition=[&](double pk,double acid,double base) {
      const double f=1/(1+pow(10.,pk-ph));
      if (acid) active.emplace_back(Band{acid,30,1},1-f);
      if (base) active.emplace_back(Band{base,32,1},f);
    };
    switch (v.indicator) {
      case 1: transition(9.3,0,553); break;
      case 2: transition(3.7,508,464); break;
      case 3: transition(7.1,433,616); break;
      case 4: transition(3.7,508,464); transition(7.1,433,616); transition(9.3,0,553); break;
    }
  }
  float peak=0,nm=0;
  for (int i=0;i<bins;++i) {
    const double wavelength=scan_start_nm+double(scan_end_nm-scan_start_nm)*i/(bins-1);
    double total=0;
    for (const auto& [band,c] : active) {
      double z=(wavelength-band.nm)/band.sigma;
      total+=c*band.epsilon*exp(-.5*z*z);
    }
    out[i]=float(total);
    if (out[i]>peak) { peak=out[i]; nm=float(wavelength); }
  }
  *peak_nm=nm; *peak_abs=peak;
  return 0;
} catch (...) { return 1; }

int32_t chemsim_observe(ChemLabSim *s,int32_t id,uint32_t instrument) try {
  if (!s || (instrument!=CHEM_SCAN && instrument!=CHEM_FLAME)) return 1;
  auto& v=s->vessels.at(id);
  if (!v.aqueous) return 1;
  if (instrument==CHEM_FLAME) {
    float rgb[3], intensity;
    uint32_t bit=0;
    if (chemsim_vessel_flame_test(s,id,rgb,&intensity,&bit) || !bit) return 1;
  }
  v.evidence|=instrument;
  return 0;
} catch (...) { return 1; }

uint32_t chemsim_evidence(const ChemLabSim *s,int32_t id) try {
  return s ? s->vessels.at(id).evidence : 0;
} catch (...) { return 0; }

int32_t chemsim_titration_start(ChemLabSim *s,int32_t id,int32_t start) try {
  if (!s || (start!=0 && start!=1)) return 1;
  auto& v=s->vessels.at(id);
  if (start && !v.aqueous) return 1;
  if (start) v.titration={{0,-log10(hydrogen(v))}};
  else v.titration.clear();
  return 0;
} catch (...) { return 1; }

int32_t chemsim_instrument_dose_ml(ChemLabSim *s,int32_t id,const char *key,double ml) {
  if (!key || !valid(ml) || ml<=0) return 1;
  return !mutate(s,id,[&](Vessel &v) {
    dose(*s,v,key,ml,true);
    recordDrop(v,ml);
  });
}

int32_t chemsim_titration_read(const ChemLabSim *s,int32_t id,ChemTitrationSummary *out,
                               ChemTitrationPoint *points,int32_t capacity) try {
  if (!s || !out || capacity<0) return 1;
  const auto& v=s->vessels.at(id);
  const auto& t=v.titration;
  if (points && size_t(capacity)<t.size()) return 1;
  static constexpr double range[][2]={{0,0},{8.2,10},{3.1,4.4},{6.,7.6},{1.,14.}};
  ChemTitrationSummary a{int(t.size()),!t.empty(),v.indicator,range[v.indicator][0],
                         range[v.indicator][1],-1,0};
  auto slope=[&](size_t i){return (t[i].ph-t[i-1].ph)/(t[i].ml-t[i-1].ml);};
  for (size_t i=2;i+1<t.size();++i) {
    const double m=slope(i);
    if (abs(m)>abs(a.slope) && abs(m)>abs(slope(i-1)) && abs(m)>=abs(slope(i+1)) &&
        abs(t[i].ph-t[i-1].ph)>.025) {
      a.endpoint_ml=(t[i].ml+t[i-1].ml)*.5;
      a.slope=m;
    }
  }
  if (points) copy(t.begin(),t.end(),points);
  *out=a;
  return 0;
} catch (...) { return 1; }
int32_t chemsim_vessel_get_composition_json_utf8(const ChemLabSim *s,
                                                 int32_t id, char *buf,
                                                 size_t size) try {
  if (!s)
    return 1;
  const auto &v = s->vessels.at(id);
  if (v.blind) {
    if (buf && size) buf[0]=0;
    return 1;
  }
  auto a = snapshot(*s, v);
  Json j = {{"ph", a.ph},
            {"temperature_c", a.temperature_c},
            {"volume_litres", a.liquid_volume_litres},
            {"last_equation", v.equation},
            {"species", Json::array()}};
  for (const auto &[key, n] : v.mol)
    if (n > 0)
    {
      Json item = {{"id", key}, {"moles", n}, {"formula", v.mol.registry()[v.mol.registry().require(key)].label}};
      if (v.aqueous > 0 && (key == "glucose" || key == "Na" || key == "Cl" ||
          key == "K" || key == "I" || key == "Cu" || key == "Ag" || key == "ammine"))
        item["molar"] = n / v.aqueous;
      if (key == "glucose") item["grams"] = n * s->catalog.at("glucose").mass;
      j["species"].push_back(item);
    }
  for (const auto& [key,p]:v.products)
    j["species"].push_back({{"id","smiles:"+key},{"smiles",key},{"moles",p.moles},
      {"formula",p.molecule->formula},{"grams",p.moles*p.molecule->mass}});
  for (const auto &[key, n] : v.dry)
    j["species"].push_back({{"id", key}, {"moles", n}, {"dry", true}, {"grams", n*s->catalog.at(key).mass},
                            {"formula", s->catalog.at(key).formula + "(s)"}});
  if (freshSpeciation(v) && v.equilibrium.complexes) {
    // These concentrations are a subdivision of the analytical pools.
    // They must not be added to the mole totals a second time.
    auto& spec=j["speciation_molar"];
    const auto& cache=v.equilibrium;
    for (int i=0;i<cache.complexes;++i)
      spec[v.mol.registry()[cache.secondary[i]].name]=cache.molarity[i];
    for (int i=0;i<cache.count;++i)
      spec[v.mol.registry()[cache.ids[i]].name]=speciatedMolarity(v,cache.ids[i]);
  }
  return writeText(j.dump(), buf, size);
} catch (...) {
  return 1;
}
