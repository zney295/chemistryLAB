#pragma once
#include "state/vessel_state.hpp"

namespace chem {
inline constexpr double gas_ml_per_mol = 24450.;
struct GasSpec {
  std::string_view product, formula;
  double mass;
  RGB rgb;
  bool absorbed;
  int hazards;
  ChemSplintResult splint;
};
inline constexpr GasSpec gases[] = {
    {"H2", "H2", 2., {.85f,.92f,1.f}, false, CHEM_FLAMMABLE, CHEM_SPLINT_POP},
    {"NH3gas", "NH3", 17., {.90f,.96f,.92f}, true, CHEM_TOXIC, CHEM_SPLINT_TOXIC_CLOUD},
    {"O2", "O2", 32., {.82f,.93f,1.f}, false, CHEM_OXIDIZER, CHEM_SPLINT_RELIGHT},
    {"CO2", "CO2", 44., {.88f,.90f,.92f}, false, 0, CHEM_SPLINT_EXTINGUISH},
    {"NO2", "NO2", 46., {.62f,.22f,.06f}, true, CHEM_TOXIC, CHEM_SPLINT_TOXIC_CLOUD},
    {"Cl2", "Cl2", 71., {.68f,.82f,.20f}, true, CHEM_TOXIC | CHEM_OXIDIZER, CHEM_SPLINT_TOXIC_CLOUD}};
static_assert(std::size(gases) == GasAmounts{}.size());
inline constexpr size_t hydrogen_index = 0;
static_assert(gases[hydrogen_index].product == "H2");
inline constexpr double h2_stress_moles = .00065, h2_stress_seconds = .85;

double gasCapacityMl(const Vessel& v);
double totalGas(const GasAmounts& amounts);
size_t dominantGas(const GasAmounts& amounts);
int gasHazards(const GasAmounts& amounts);
double henryTransfer(const Species&,double kelvin,double liquid_l,double head_l,
                     double dissolved_mol,double gas_mol,double seconds,double stir=0);
void exchangeGases(Vessel&,double seconds,double stir=0);
void drawGas(Vessel& source,Vessel& receiver,int method,double dt);
ChemGasTrapState trapState(const Vessel& source,const Vessel& receiver);
} // namespace chem
