#pragma once
#include "catalog/species_registry.hpp"
#include <memory>

struct Reagent {
  std::string formula;
  double mass, density, fraction;
  std::vector<std::string> species;
  double solubility_g_l = 0;
  int dry_hazards = 0;
  RGB solid_rgb{1.f,1.f,1.f};
  std::vector<SpeciesId> ids;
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
struct ReactionRecord {
  std::string id;
  std::vector<Component> terms;
  int electrons = 0;
  double ksp = 0, E0_298 = 0, heat = 0;
};
struct ChemCatalog {
  SpeciesRegistry species;
  std::map<std::string, OpticalSpecies, std::less<>> optics;
  std::string supplies;
  std::map<std::string, Contract, std::less<>> contracts;
  std::map<std::string, Reagent, std::less<>> reagents;
  std::vector<ReactionRecord> equilibria, redox, reactions;
};
namespace chem {
std::shared_ptr<const ChemCatalog> catalogFromMemory(const char* reagents, const char* contracts);
std::shared_ptr<const ChemCatalog> catalogFromDirectory(const char* dir);
}
