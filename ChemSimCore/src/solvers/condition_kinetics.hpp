#pragma once
#include "catalog/species_registry.hpp"
#include <optional>

struct Vessel;
namespace chem {
enum Solvent : unsigned { polar_protic = 1, polar_aprotic = 2, nonpolar = 4 };
enum Apparatus { open = 0, reflux = 1, distill_simple = 2, distill_frac = 3 };
enum Atmosphere { air = 0, nitrogen = 1, argon = 2 };
enum class Stage {
  dry,
  hydration,
  neutralization,
  buffering,
  dissolution,
  assay,
  dehydration,
  silver,
  decomposition,
  peroxide,
  organic,
  count
};
struct Interval {
  double min = -1e30, max = 1e30;
  bool contains(double x) const { return x >= min && x <= max; }
};
struct Conditions {
  double temp_c = 25, pressure_atm = 1, ph = 7;
  unsigned solvents = 0;
  int apparatus = open;
  bool anhydrous = false, inert_atmosphere = false, uv_light = false;
};
struct ConditionRule {
  Interval temp_c, pressure_atm, ph;
  unsigned solvent_classes = 0, apparatus_modes = 0;
  std::optional<bool> anhydrous, inert_atmosphere, uv_light;
  std::vector<SpeciesId> catalysts_required, any_present;
  std::vector<std::pair<SpeciesId, double>> catalysts_optional, min_eq, min_molar;
  bool matches(const Conditions &, const Vessel &, double substrate_mol) const;
  double catalystShift(const Vessel &) const;
};
struct Arrhenius {
  double A = 1, Ea = 0; // s^-1 and J/mol
  double rate(double temp_c, double delta_Ea = 0, double steric = 1, double electronic = 1,
              double condition = 1) const;
};
struct RateFactors {
  double substrate_shift = 0, solvent_shift = 0, steric = 1, electronic = 1, condition = 1;
};
// A bound is a linear combination of analytical pools and solvent volume.
struct ExtentBound {
  double molar = 0, divisor = 1;
  std::vector<std::pair<SpeciesId, double>> weights;
  double available(const Vessel &) const;
};
struct Pathway {
  std::string id, equation, graph_template;
  SpeciesId agent = no_species;
  std::vector<Component> terms;
  double heat = 0;
  // Each sequence is a simultaneous competition. Later sequences can
  // consume products or proton budgets established by earlier ones.
  int sequence = 0;
  std::vector<ExtentBound> bounds;
  Stage stage = Stage::organic;
  ConditionRule when;
  Arrhenius kinetics;
  bool immediate = false, foam = false;
  int hazard = 0, priority = 0;
  double rate(const Conditions &, const Vessel &, double substrate_mol, RateFactors = {}) const;
};
Conditions conditions(const Vessel &, bool include_ph = true);
double competitiveExtent(double available, double rate, double total_rate, double seconds);
double runSpecials(Vessel &, Stage, double dt);
} // namespace chem
