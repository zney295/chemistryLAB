#pragma once
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

using SpeciesId = std::uint16_t;
inline constexpr SpeciesId no_species = std::numeric_limits<SpeciesId>::max();
using RGB = std::array<float, 3>;
struct Band { double nm, sigma, epsilon; };
struct OpticalSpecies {
  RGB rgb{};
  std::vector<Band> bands;
};
enum class Phase { aqueous, solid, gas, organic, marker };
using Elements = std::map<std::string, int>;
namespace chem::organic { struct Molecule; }
struct Fluid {
  unsigned solvent_class=0;
  double bp_c=0, vaporization_j_mol=0;
  std::array<double,3> antoine{}; // log10(P/mmHg), T in degrees Celsius
  std::array<double,2> range_c{};
  bool volatile_liquid=false;
};
struct Species {
  std::string name, formula, label, smiles;
  Phase phase = Phase::aqueous;
  Elements atoms;
  int charge = 0;
  int hazards=0;
  bool soluble_organic=false;
  double mass = 0, density = 0;
  double dHf_298 = 0; // kJ/mol
  double henry_cp = 0, henry_temp = 0; // mol/(m^3 Pa), K
  double hydrolysis = 0;
  int protons = 0; // H already present in the analytical formula relative to the base
  std::vector<double> pKa;
  std::array<double,9> log_protonation{}; // cumulative ln(beta), indexed by added H
  OpticalSpecies optics;
  std::shared_ptr<const chem::organic::Molecule> molecule;
  Fluid fluid;
};
struct Component {
  SpeciesId id;
  int coefficient; // positive on the product side
};
struct FormulaBalance {
  std::map<std::string, double> atoms;
  double charge = 0;
  void add(const Species& species, double amount);
  bool balanced(double tolerance = 1e-10) const;
};

class SpeciesRegistry {
  struct NameHash {
    using is_transparent = void;
    size_t operator()(std::string_view s) const noexcept {
      return std::hash<std::string_view>{}(s);
    }
  };
  std::unordered_map<std::string, SpeciesId, NameHash, std::equal_to<>> ids;
  std::vector<Species> rows;
public:
  SpeciesId append(Species definition, const std::vector<std::string>& aliases);
  SpeciesId find(std::string_view name) const noexcept {
    const auto it = ids.find(name);
    return it == ids.end() ? no_species : it->second;
  }
  SpeciesId require(std::string_view name) const;
  const Species& operator[](SpeciesId id) const { return rows.at(id); }
  size_t size() const noexcept { return rows.size(); }
  void validate(std::string_view name, std::span<const Component> terms,
                int consumed_electrons = 0) const;
  static Elements elements(std::string_view formula);
};
