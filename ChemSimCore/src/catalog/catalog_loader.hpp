#pragma once
#include "catalog/species_registry.hpp"
#include "solvers/condition_kinetics.hpp"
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
  std::string id, equation;
  std::vector<Component> terms;
  double heat = 0;
};
struct EquilibriumRule : ReactionRecord {
  SpeciesId product = no_species;
  std::string polymorph_group;
  double ksp = 0, log_beta = 0, dlnK_dT = 0, max_temp_c = 1e9;
  bool pooled = false, needs_base = false;
  // Optional conditional constant for a prepared concentrated reagent.
  double alkaline_log_beta = 0, endpoint_molar = 0;
};
struct KineticModifier {
  enum class Action { inhibit, passivate, select, scale };
  Action action{};
  std::string partner;
  double min_temp = -273.15, max_temp = 1e9, scale = 1;
  std::vector<std::pair<SpeciesId, double>> min_molar, max_molar;
};
struct RedoxCouple : ReactionRecord {
  int electrons = 0;
  double E0_298 = 0, dE0_dT = 0, eta_ox = 0, eta_red = 0;
  double Ea = 0, log10_A = 0, diffusion = 0;
  double surface_speed = 0;
  bool oxidation = true, reduction = true, on_contact = true;
  std::vector<std::string> partners;
  SpeciesId oxidant = no_species, reductant = no_species, deposit = no_species;
  std::vector<KineticModifier> modifiers;
  std::map<std::string,std::string,std::less<>> equations;
};
struct RedoxPair : ReactionRecord {
  size_t acceptor = 0, donor = 0;
  int electrons = 0;
};
struct ChemCatalog {
  SpeciesRegistry species;
  std::map<std::string, OpticalSpecies, std::less<>> optics;
  std::string supplies;
  std::map<std::string, Contract, std::less<>> contracts;
  std::map<std::string, Reagent, std::less<>> reagents;
  std::vector<EquilibriumRule> equilibria;
  std::vector<RedoxCouple> redox;
  std::vector<RedoxPair> pairs;
  std::vector<chem::Pathway> reactions;
  std::array<size_t, size_t(chem::Stage::count) + 1> offsets{};
  std::span<const chem::Pathway> pathways(chem::Stage stage) const {
    const auto i = size_t(stage);
    return std::span{reactions}.subspan(offsets[i], offsets[i + 1] - offsets[i]);
  }
  std::map<std::string,SpeciesId,std::less<>> organic_ids;
};
namespace chem {
std::shared_ptr<const ChemCatalog> catalogFromMemory(const char* reagents, const char* contracts);
std::shared_ptr<const ChemCatalog> catalogFromDirectory(const char* dir);
}
