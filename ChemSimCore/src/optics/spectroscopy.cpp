#include "optics/spectroscopy.hpp"
#include "solvers/thermal_phase.hpp"
#include "solvers/gas_system.hpp"
#include "solvers/acid_base.hpp"
#include "solvers/equilibrium_solver.hpp"
#include "catalog/minerals.hpp"
#include <cmath>

using namespace std;
namespace chem {
void optics(ChemVesselVisualSnapshot &s, int indicator) {
  auto transition = [&](double pk) { return 1 / (1 + pow(10., pk - s.ph)); };
  auto blend = [&](RGB a, RGB b, double t) {
    for (int i = 0; i < 3; i++)
      s.absorbance_rgb[i] += static_cast<float>(a[i] * (1 - t) + b[i] * t);
  };
  constexpr RGB red{0, 1, 1}, yellow{0, 0, 1}, blue{1, .5, 0}, green{1, 0, 1};
  switch (indicator) {
  case CHEM_IND_PHENOLPHTHALEIN:
    blend({}, {0, 1, .3f}, transition(9.3));
    break;
  case CHEM_IND_METHYL_ORANGE:
    blend(red, yellow, transition(3.7));
    break;
  case CHEM_IND_BROMOTHYMOL_BLUE:
    blend(yellow, blue, transition(7.1));
    break;
  case CHEM_IND_UNIVERSAL:
    if (s.ph < 5)
      blend(red, yellow, transition(3));
    else if (s.ph < 7)
      blend(yellow, green, transition(6));
    else if (s.ph < 10)
      blend(green, blue, transition(8.5));
    else
      blend(blue, {.4f, 1, 0}, transition(11));
    break;
  }
}
ChemVesselVisualSnapshot snapshot(const ChemLabSim &sim, const Vessel &v) {
  ChemVesselVisualSnapshot s{};
  auto n = [&](const char *key) { return v.get(key); };
  s.temperature_c = v.temp;
  s.ph = 7;
  double layer = organicVolume(v);
  s.liquid_volume_litres = liquidVolume(v);
  if (layer)
    s.organic_layer_fraction = static_cast<float>(layer / s.liquid_volume_litres);
  if (layer && n("Iorg"))
    for (int i=0;i<3;++i)
      s.organic_absorbance_rgb[i]=float(sim.optics.at("Iorg").rgb[i]*n("Iorg")/layer);
  if (v.aqueous) {
    double h = hydrogen(v);
    s.ph = -log10(h);
    s.ionic_strength_molar = freshSpeciation(v)?v.equilibrium.strength:balance(v,h).strength;
    auto absorb = [&](const char *id, RGB eps) {
      for (int i = 0; i < 3; i++)
        s.absorbance_rgb[i] += static_cast<float>(eps[i] * n(id) / v.aqueous);
    };
    for (const auto &[id, optical] : sim.optics)
      if (id!="Iorg") absorb(id.c_str(), optical.rgb);
    optics(s, v.indicator);
  }
  s.viscosity_cp = static_cast<float>(.89 * exp(clamp(.023 * (25 - v.temp), -4., 4.)) +
                   .08 * s.ionic_strength_molar);
  s.refractive_index = static_cast<float>(1.333 + .009 * s.ionic_strength_molar);
  s.solid_volume_litres =
      .001 *
      (7.09 * (n("CuMetal") + n("coating")) + 9.16 * n("ZnMetal") +
       14*n("MgMetal")+7.1*n("FeMetal")+10*n("AlMetal")+10.3*n("AgMetal")+
       16.8 * n("lime") + 33.5 * n("portlandite") + 10.3 * n("mirror") +
       23.75 * n("NaMetal") + 45.36 * n("KMetal") + 17.35 * n("catalyst"));
  int dryHazards = 0;
  double largestDry = 0;
  for (auto &[id, x] : v.dry) {
    auto &r = sim.catalog.at(id);
    if (x > 0) dryHazards |= r.dry_hazards;
    // Legacy records share a placeholder density. Use anhydrous crystal
    // densities (g/mL) for dry volume only, preserving stock dosing.
    static constexpr pair<const char *, double> crystals[] = {
        {"Pb(NO3)2", 4.53}, {"KI", 3.13}, {"NH4NO3", 1.72},
        {"BaCl2", 3.856}, {"CaCl2", 2.15}};
    double density = r.density;
    if (density == 2)
      for (auto [formula, value] : crystals)
        if (r.formula == formula)
          density = value;
    const auto dryVolume = .001 * x * r.mass / density;
    s.solid_volume_litres += dryVolume;
    if (dryVolume > largestDry) {
      // Reuse the solid layer's appearance without reporting a chemical
      // precipitate or clouding a clear solution. Actual precipitates win.
      largestDry = dryVolume;
      s.precipitate_morphology = CHEM_MORPH_CRYSTALLINE;
      copy_n(r.solid_rgb.begin(), 3, s.precipitate_rgb);
    }
  }
  double largest = 0;
  for (auto &m : minerals) {
    double vol = n(m.solid) * m.ml * .001;
    s.solid_volume_litres += vol;
    s.precipitate_height_m += static_cast<float>(vol * .4);
    if (vol > largest) {
      largest = vol;
      s.precipitate_morphology = m.morphology;
      copy_n(m.color.begin(), 3, s.precipitate_rgb);
      copy_n(m.color.begin(), 3, s.scatter_tint_rgb);
    }
  }
  s.turbidity = static_cast<float>(1 - exp(-2000 * s.precipitate_height_m));
  s.silver_mirror_coverage = static_cast<float>(-expm1(-500 * n("mirror")));
  s.metal_coating_coverage = static_cast<float>(-expm1(-200 * n("coating")));
  if (n("coating")) {
    s.metal_coating_rgb[0] = .85f;
    s.metal_coating_rgb[1] = .45f;
    s.metal_coating_rgb[2] = .24f;
  }
  s.bubble_rate_hz = static_cast<float>(80 * (-expm1(-200 * v.gas)));
  copy_n(v.plume.begin(), 3, s.gas_plume_rgb);
  s.gas_plume_opacity = static_cast<float>(-expm1(-100 * v.foam));
  if (v.hazard & CHEM_TOXIC)
    s.gas_plume_opacity = static_cast<float>(-expm1(-500 * v.gas));
  const int risks = ((n("hexane")+n("toluene")+n("methanol")+n("isopropanol")+n("acetone")+n("EtOH"))>0 ? CHEM_FLAMMABLE : 0) |
      ((n("MnO4")+n("dichromate")+n("ClO")+n("nitrite")+n("peroxide"))>1e-12 ? CHEM_OXIDIZER : 0) |
      ((n("Cd")+n("Pb")+n("Co")+n("Ni")+n("CoCl4")+n("phenol")+n("methanol")+n("dichromate")+n("nitrite"))>1e-9 ? CHEM_TOXIC : 0);
  s.hazard_flags = risks | dryHazards | v.hazard | gasHazards(v.trap.moles) | (v.temp > 60 ? CHEM_HOT : 0) |
                   (s.ph < 2 || s.ph > 12 ? CHEM_CORROSIVE : 0);
  for(auto id:v.mol.ids()) if(v.get(id)>1e-12) s.hazard_flags|=v.mol.registry()[id].hazards;
  // Condensed steam is separate from the chemical gas and trap budgets.
  // Gas-specific colors and risk tracking take priority over steam.
  if (v.mist > 0 && v.aqueous > 0 && n("H2O") > 0 && v.temp > 92 && !(s.hazard_flags & CHEM_TOXIC)) {
    const float t = static_cast<float>(clamp((v.temp - 92.) / 8., 0., 1.));
    const float mist = static_cast<float>(v.mist) * .46f * t * t * (3.f - 2.f * t);
    if (mist > s.gas_plume_opacity) {
      s.gas_plume_opacity = mist;
      s.gas_plume_rgb[0] = .84f;
      s.gas_plume_rgb[1] = .92f;
      s.gas_plume_rgb[2] = 1.f;
    }
    s.bubble_rate_hz = max(s.bubble_rate_hz, static_cast<float>(v.mist) * 32.f * clamp((t - .75f) * 4.f, 0.f, 1.f));
  }
  return s;
}
} // namespace chem
using namespace chem;
int32_t chemsim_vessel_get_flame_rgb(const ChemLabSim *s, int32_t id,
                                     float rgb[3], float *intensity) {
  return chemsim_vessel_flame_test(s, id, rgb, intensity, nullptr);
}

int32_t chemsim_vessel_flame_test(const ChemLabSim *s, int32_t id, float rgb[3],
                                 float *intensity, uint32_t *signature) try {
  if (signature) *signature = 0;
  if (!s || !rgb || !intensity)
    return 1;
  const auto &v = s->vessels.at(id);
  struct Flame {
    const char *ion;
    RGB color;
    uint32_t bit;
  };
  static constexpr Flame flames[] = {
      {"Na", {1, .76f, .04f}, CHEM_FLAME_NA},
      {"K", {.77f, .48f, 1}, CHEM_FLAME_K},
      {"Cu", {.03f, 1, .45f}, CHEM_FLAME_CU},
      {"Sr", {1, .02f, .08f}, CHEM_FLAME_SR},
      {"Ba", {.54f, 1, .08f}, CHEM_FLAME_BA},
      {"Li", {.88f, .01f, .21f}, CHEM_FLAME_LI},
      {"Ca", {1, .32f, .03f}, CHEM_FLAME_CA}};
  uint32_t spectrum = 0;
  double strongest = 0;
  RGB color{};
  for (auto &f : flames) {
    double amount = v.get(f.ion);
    if (amount > strongest) {
      strongest = amount;
      color = f.color;
      spectrum = f.bit;
    }
  }
  copy_n(color.begin(), 3, rgb);
  *intensity =
      v.aqueous ? static_cast<float>(-expm1(-50 * strongest / v.aqueous)) : 0;
  if (signature && *intensity >= .01f) *signature = spectrum;
  return 0;
} catch (...) {
  return 1;
}
int32_t chemsim_liquid_rgb(const ChemVesselVisualSnapshot *v, float rgb[3]) {
  if (!v || !rgb || !(v->liquid_volume_litres > 0)) return 1;
  for (int i=0; i<3; ++i)
    rgb[i] = std::lerp(std::exp(-v->absorbance_rgb[i]), v->scatter_tint_rgb[i],
                       std::clamp(v->turbidity,0.f,1.f));
  return 0;
}
