#include "career/contracts.hpp"
#include "api/api_support.hpp"
#include <set>
#include <sstream>
#include <json.hpp>

using namespace std;
using namespace chem;
using Json = nlohmann::json;
namespace chem {
struct Standard { const char *stock,*ion; };
constexpr Standard single[]={{"HNO3-1M","H+"},{"NaOH","OH-"},{"LiNO3","Li+"},{"KNO3","K+"},
    {"NaNO3","Na+"},{"Sr(NO3)2","Sr2+"},{"Ba(NO3)2","Ba2+"},{"Ca(NO3)2","Ca2+"},{"AgNO3","Ag+"}};
constexpr Standard chromatic[]={{"Cu(NO3)2","Cu2+"},{"Fe(NO3)3","Fe3+"},{"NiSO4","Ni2+"},{"CoCl2","Co2+"}};
constexpr Standard flame[]={{"LiNO3","Li+"},{"KNO3","K+"},{"NaNO3","Na+"},{"Sr(NO3)2","Sr2+"},{"Ca(NO3)2","Ca2+"}};
constexpr Standard precipitating[]={{"AgNO3","Ag+"},{"Pb(NO3)2","Pb2+"},{"Ba(NO3)2","Ba2+"}};

struct Dispatch {
  vector<Standard> components;
  int budget;
  double concentration;
  double color_molar = 0, flame_molar = 0;
};

// Integer-only draws give identical cases across C++ runtimes and platforms.
Dispatch dispatch(uint64_t seed,int tier) {
  auto draw=[&](size_t n) {
    uint64_t x=(seed+=UINT64_C(0x9e3779b97f4a7c15));
    x=(x^(x>>30))*UINT64_C(0xbf58476d1ce4e5b9);
    x=(x^(x>>27))*UINT64_C(0x94d049bb133111eb);
    return ((x^(x>>31))>>31)%n;
  };
  Dispatch d{{},tier+1,.005*(1+draw(10))};
  if (tier==1) d.components.push_back(single[draw(size(single))]);
  if (tier==2) {
    d.components.push_back(chromatic[draw(size(chromatic))]);
    if (draw(2)) d.components.push_back(flame[draw(size(flame))]);
  }
  if (tier==3) {
    // All nitrate stocks so no precipitate forms before the player's first test.
    d.components.push_back(precipitating[draw(size(precipitating))]);
    d.components.push_back(chromatic[draw(2)]);
    if (draw(2)) d.components.push_back(flame[draw(size(flame))]);
  }
  // Vary concentrations independently without changing the seeded ion set.
  // Keep the flame tracer dominant over Cu/Ba when those tests overlap.
  d.color_molar=.0025*(2+draw(10));
  d.flame_molar=.05+.0025*(1+draw(10));
  return d;
}

// Split UTF-8 only at scalar boundaries. The keys below point into static
// literals. Never depend on the OS locale or case-convert individual bytes.
string_view takeSymbol(string_view &text) {
  size_t count = 1;
  while (count < text.size() && (static_cast<unsigned char>(text[count]) & 0xc0) == 0x80) ++count;
  const auto symbol = text.substr(0, count);
  text.remove_prefix(count);
  return symbol;
}

string ionKey(string_view input) {
  static const auto fold = [] {
    map<string_view,string_view> keys;
    auto pairSymbols = [&](string_view from, string_view to) {
      while (!from.empty() && !to.empty()) keys.emplace(takeSymbol(from),takeSymbol(to));
    };
    // Latin (including Polish, Turkish and Vietnamese), Russian and the
    // compatibility forms used by CJK keyboards. Other scripts pass through.
    pairSymbols("ABCDEFGHIJKLMNOPQRSTUVWXYZÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÐÑÒÓÔÕÖØÙÚÛÜÝÞĀĂĄĆĈĊČĎĐĒĔĖĘĚĜĞĠĢĤĦĨĪĬĮĲĴĶĹĻĽĿŁŃŅŇŊŌŎŐŒŔŖŘŚŜŞ"
                "ŠŢŤŦŨŪŬŮŰŲŴŶŸŹŻŽƠƯẠẢẤẦẨẪẬẮẰẲẴẶẸẺẼẾỀỂỄỆỈỊỌỎỐỒỔỖỘỚỜỞỠỢỤỦỨỪỬỮỰỲỴỶỸАБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ",
                "abcdefghijklmnopqrstuvwxyzàáâãäåæçèéêëìíîïðñòóôõöøùúûüýþāăąćĉċčďđēĕėęěĝğġģĥħĩīĭįĳĵķĺļľŀłńņňŋōŏőœŕŗřśŝş"
                "šţťŧũūŭůűųŵŷÿźżžơưạảấầẩẫậắằẳẵặẹẻẽếềểễệỉịọỏốồổỗộớờởỡợụủứừửữựỳỵỷỹабвгдеёжзийклмнопрстуфхцчшщъыьэюя");
    pairSymbols("İı⁺⁻₊₋−⁰¹²³⁴⁵⁶⁷⁸⁹₀₁₂₃₄₅₆₇₈₉（）", "ii+-+--01234567890123456789()");
    pairSymbols("ＡＢＣＤＥＦＧＨＩＪＫＬＭＮＯＰＱＲＳＴＵＶＷＸＹＺ", "abcdefghijklmnopqrstuvwxyz");
    pairSymbols("ａｂｃｄｅｆｇｈｉｊｋｌｍｎｏｐｑｒｓｔｕｖｗｘｙｚ０１２３４５６７８９＋－", "abcdefghijklmnopqrstuvwxyz0123456789+-");
    keys["Ⅲ"] = keys["ⅲ"] = "iii";
    keys["ß"] = keys["ẞ"] = "ss";
    for (auto space : {"^"," ","\t","\n","\r","\f","\v","\u00a0","\u202f","\u2009","\u3000"})
      keys[space] = "";
    return keys;
  }();
  string result;
  result.reserve(input.size());
  while (!input.empty()) {
    const auto symbol = takeSymbol(input);
    const auto it = fold.find(symbol);
    result += it == fold.end() ? symbol : it->second;
  }
  return result;
}

bool identify(const vector<string>& targets,const char *csv,ChemEndlessGrade& g) {
  if (!csv || !*csv || strlen(csv)>256 || csv[strlen(csv)-1]==',') return false;
  istringstream in(csv);
  set<string> unique;
  g.expected_count=int(targets.size());
  string item;
  int count=0;
  while (getline(in,item,',')) {
    const auto key=ionKey(item);
    if (key.empty() || count==3) return false;
    if (unique.insert(key).second && any_of(targets.begin(),targets.end(),
        [&](const string& ion){return key==ionKey(ion);})) {
      g.correct_mask|=1<<count;
      ++g.identified;
    }
    ++count;
  }
  g.exact=g.identified==count && count==g.expected_count;
  g.accuracy=70*g.identified/max(count,g.expected_count);
  return true;
}
}

int32_t chemsim_endless_generate(ChemLabSim *s,uint64_t seed,int32_t tier,int32_t id,
                                 char *buf,size_t size) try {
  if (!s || id<0 || tier<1 || tier>3 || !buf || !size) return 1;
  const auto d=dispatch(seed,tier);
  Vessel v=emptyVessel(*s,id);
  v.contract="@dispatch";
  v.blind=true;
  double mmol[3]{}, water=50.;
  for (size_t i=0;i<d.components.size();++i) {
    double molar=d.concentration;
    if (tier>=2) {
      const auto color_index=size_t(tier-2);
      if (i==color_index) molar=d.color_molar;
      if (i>color_index) molar=d.flame_molar;
    }
    mmol[i]=50.*molar;
    if (string_view(d.components[i].stock).ends_with("-1M")) water-=mmol[i];
  }
  dose(*s,v,"water",water,true);
  for (size_t i=0;i<d.components.size();++i) {
    const auto *key=d.components[i].stock;
    if (string_view(key).ends_with("-1M")) dose(*s,v,key,mmol[i],true);
    else dose(*s,v,key,mmol[i]*.001*s->catalog.at(key).mass,false);
  }
  Json brief={{"case",to_string(seed)},{"tier",tier},{"budget",d.budget},
    {"methods",{"pH","UV-Vis","flame","filter","precipitation"}},{"volume_ml",50}};
  if (writeText(brief.dump(),buf,size)) return 1;
  s->vessels.insert_or_assign(id,std::move(v));
  return 0;
} catch (...) { return 1; }

int32_t chemsim_endless_reveal(ChemLabSim *s, int32_t id) {
  if (!s) return 1;
  auto it = s->vessels.find(id);
  if (it == s->vessels.end() || it->second.contract != "@dispatch") return 1;
  it->second.blind = false;
  return 0;
}

int32_t chemsim_endless_evaluate(const ChemLabSim *s,uint64_t seed,int32_t tier,const char *guess,
    int32_t used,double elapsed,int32_t incident,ChemEndlessGrade *out) try {
  if (!s || tier<1 || tier>3 || !out || used<0 || !isfinite(elapsed) || elapsed<0) return 1;
  const auto d=dispatch(seed,tier);
  vector<string> targets;
  for (const auto& component:d.components) targets.push_back(component.ion);
  ChemEndlessGrade grade{};
  if (!identify(targets,guess,grade)) return 1;
  if (grade.identified) {
    grade.economy=15-5*clamp(used-d.budget,0,3);
    grade.safety=incident ? 0 : 15;
  }
  grade.score=grade.accuracy+grade.economy+grade.safety;
  if (grade.exact) {
    grade.credits=tier*grade.score/2;
    grade.rank_xp=tier*grade.score;
  }
  *out=grade;
  return 0;
} catch (...) { return 1; }
