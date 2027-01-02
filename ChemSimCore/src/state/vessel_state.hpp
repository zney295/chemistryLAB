#pragma once
#include "chemsim/chemsim_c_api.h"
#include "state/species_amounts.hpp"

using GasAmounts = std::array<double, 6>;
// Speciation is a view of the analytical ledger, never additional matter.
struct EquilibriumState {
  static constexpr int max_basis = 24, max_solids = 24, max_complexes = 32;
  uint64_t revision = 0;
  int count = 0, complexes = 0;
  std::array<SpeciesId,max_basis> ids{};
  std::array<double,max_basis> y{};
  std::array<SpeciesId,max_complexes> secondary{};
  std::array<double,max_complexes> molarity{};
  double volume = 0, temperature = 25, strength = 0, h = 1e-7;
  bool nonideal = false;
};
struct GasTrap {
  GasAmounts moles{};
  size_t last_inlet = moles.size();
  int method = CHEM_GAS_NONE;
  bool water_absorbed = false, wrong_density = false;
};
struct MolecularProduct {
  std::shared_ptr<const chem::organic::Molecule> molecule;
  double moles=0;
};
struct Vessel {
  explicit Vessel(std::shared_ptr<const ChemCatalog> data) : mol(std::move(data)) {}
  SpeciesAmounts mol;
  // Unknown products are local to a vessel. Catalog compounds always use mol.
  std::map<std::string,MolecularProduct,std::less<>> products;
  std::map<std::string,double,std::less<>> dry;
  int apparatus_mode = 0, atmosphere = 0;
  double pressure_atm = 1.;
  bool uv_light = false;
  enum class Activity { ideal, debye_huckel };
  Activity activity = Activity::ideal;
  EquilibriumState equilibrium;
  std::vector<SpeciesId> passivation;
  const ChemCatalog& data() const { return mol.data(); }
  double get(std::string_view name) const { return mol.get(name); }
  double get(SpeciesId id) const { return mol.get(id); }
  double aqueous = 0, temp = 25, capacity = 12, dilution = 0, gas = 0;
  // mol retains cumulative gas yields for assays. Only headspace can flow.
  GasAmounts headspace{};
  std::array<double,3> dissolved_gas{}, untrapped_gas{};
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
};

// Sharing the immutable catalog alone would still copy the vessel history
// on every practice clone. Detach the state once, on first write.
class VesselStore {
  using Map = std::map<int,Vessel>;
  std::shared_ptr<Map> states = std::make_shared<Map>();
  Map& write() {
    if (states.use_count()>1) states = std::make_shared<Map>(*states);
    return *states;
  }
public:
  const Vessel& at(int id) const { return states->at(id); }
  Vessel& at(int id) { return write().at(id); }
  auto find(int id) const { return std::as_const(*states).find(id); }
  auto find(int id) { return write().find(id); }
  auto end() const { return states->cend(); }
  auto end() { return write().end(); }
  void emplace(int id,const Vessel& v) { write().emplace(id,v); }
  void insert_or_assign(int id,Vessel v) { write().insert_or_assign(id,std::move(v)); }
};

struct ChemLabSim {
  explicit ChemLabSim(std::shared_ptr<const ChemCatalog> data)
    : registry(std::move(data)) {}
  const std::shared_ptr<const ChemCatalog> registry;
  // Read-only views retain the original private C++ interface.
  const decltype(ChemCatalog::reagents)& catalog = registry->reagents;
  const decltype(ChemCatalog::contracts)& contracts = registry->contracts;
  const decltype(ChemCatalog::optics)& optics = registry->optics;
  const std::string& supplies = registry->supplies;
  VesselStore vessels;
};
