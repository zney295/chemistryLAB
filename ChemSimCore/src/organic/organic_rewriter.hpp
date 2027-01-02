#pragma once
#include "organic/mol_graph.hpp"
#include "state/vessel_state.hpp"

namespace chem::organic {
// A catalog species is stored by dense ID. A synthesized structure absent
// from that catalog has a shared, immutable graph and a canonical key.
struct Compound {
  SpeciesId id = no_species;
  std::shared_ptr<const Molecule> molecule;
  double moles = 0;
  bool same(const Compound &) const;
};
std::vector<Compound> mixture(const Vessel &, bool include_solids = false);
Compound identify(const Vessel &, MolGraph);
void addAmount(Vessel &, const Compound &, double delta);
double amountOf(const Vessel &, std::string_view smiles);
struct Change {
  Compound component;
  double coefficient;
};
struct Transformation {
  const Pathway *path;
  Compound substrate;
  double rate;
  std::vector<Change> changes;
  double extent = 0;
  void change(const Compound &, double coefficient);
  void named(const Vessel &, std::string_view, double coefficient);
  void product(const Vessel &, MolGraph, double yield = 1.);
  bool balanced(const Vessel &) const;
};
std::vector<Transformation> pathways(const Vessel &, bool immediate_only = false);
void reactOrganic(Vessel &, double seconds);
} // namespace chem::organic
