#pragma once
#include "chemsim/chemsim_c_api.h"
#include <array>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
struct Band { double nm, sigma, epsilon; };
struct OpticalSpecies {
  std::array<float,3> rgb;
  std::vector<Band> bands;
};
struct Reagent {
  std::string formula;
  double mass, density, fraction;
  std::vector<std::string> species;
  double solubility_g_l = 0;
  int dry_hazards = 0;
  std::array<float,3> solid_rgb{1.f,1.f,1.f};
};
using GasAmounts = std::array<double, 6>;
struct GasTrap {
  GasAmounts moles{};
  size_t last_inlet = moles.size();
  int method = CHEM_GAS_NONE;
  bool water_absorbed = false, wrong_density = false;
};
struct Vessel {
  std::map<std::string, double, std::less<>> mol, dry;
  double aqueous = 0, temp = 25, capacity = 12, dilution = 0, gas = 0;
  // mol retains cumulative gas yields for assays. Only headspace can flow.
  GasAmounts headspace{};
  GasTrap trap;
  bool sealed = false;
  int outlet_ticks = 0;
  double sealed_h2_seconds = 0;
  double liquid_limit = 0, recovered_ml = 0;
  double fine_dry_mol = 0, milled_total_mol = 0;
  bool gradual_glucose = false, collected = false;
  // Blind samples retain this provenance after a split, independently of
  // which vessel owns the active contract or the player's grade.
  bool blind = false;
  int indicator = 0, hazard = 0;
  uint32_t milestones = 0;
  uint32_t flashes = 0;
  int shape = CHEM_SHAPE_LEGACY;
  double surface_h2 = 0, h2_rate = 0, narrow_seconds = 0, thermal_load = 0;
  uint32_t fracture = 0;
  std::array<float, 3> plume{};
  std::string equation, contract;
  std::vector<std::string> discoveries;
  void record(const std::string &eq) {
    equation = eq;
    if (std::find(discoveries.begin(), discoveries.end(), eq) == discoveries.end())
      discoveries.push_back(eq);
  }
  uint32_t evidence = 0;
  std::vector<ChemTitrationPoint> titration;
  double foam = 0, mist = 0;
  double get(const char *id) const {
    auto it = mol.find(id);
    return it == mol.end() ? 0 : it->second;
  }
};
struct Contract {
  std::string type, title, target, test_product, reagents;
  size_t order = 0;
  int chapter = 1, unlock = 0, indicator = 0;
  uint32_t required = 0;
  double mass = 0;
  bool multi = false;
  std::map<std::string, double> setup, setup_g;
  std::vector<std::string> answers, spectators;
  double molarity = 0, goal = 0, purity = 0, yield_tolerance = 0;
  std::vector<double> ph;
  bool requires_collection = false, requires_milling = false;
  double target_distillate_ml = 0;
};
struct ChemLabSim {
  std::map<std::string, OpticalSpecies, std::less<>> optics;
  std::string supplies;
  std::map<std::string, Contract, std::less<>> contracts;
  std::map<std::string, Reagent, std::less<>> catalog;
  std::map<int, Vessel> vessels;
};
