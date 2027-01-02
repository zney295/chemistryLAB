#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace chem::organic {
inline constexpr int max_atoms = 64, max_bonds = 128, max_neighbors = 8;
inline constexpr int none = -1;
enum Order : uint8_t { single = 1, double_bond = 2, triple = 3, aromatic = 4, quadruple = 5 };
struct Atom {
  uint16_t isotope, atom_class;
  uint8_t z, hydrogens, degree, ring_size;
  int8_t charge, parity;
  bool bracket, aromatic;
  uint8_t edges[max_neighbors]; // encounter order including ring-opening slots
};
struct Bond {
  uint8_t a, b, order;
  int8_t direction; // slash seen from a towards b
  bool in_ring;
};
struct MolGraph {
  Atom atoms[max_atoms];
  Bond bonds[max_bonds];
  int count, edges;
  int other(int edge, int i) const;
  int neighbor(int i, int j) const;
  int edge(int a, int b) const;
  int add(int z, int charge = 0);
  int connect(int a, int b, int order = single, int direction = 0);
  void disconnect(int a, int b);
  void setOrder(int a, int b, int order);
  void substitute(int center, int previous, int next);
  int append(const MolGraph &fragment);
  uint64_t fragment(int start, int exclude = none) const;
  MolGraph subset(uint64_t keep) const;
};
static_assert(std::is_trivial_v<MolGraph> && std::is_standard_layout_v<MolGraph>);

struct Ring {
  std::array<uint64_t, 2> edges{};
  uint64_t atoms = 0;
  int size = 0;
  bool aromatic = false;
  bool contains(int i) const { return (atoms & (uint64_t{1} << i)) != 0; }
};

enum class FunctionalGroupBit : uint32_t {
  Alkane = 1u << 0,
  Alkene = 1u << 1,
  Alkyne = 1u << 2,
  Arene = 1u << 3,
  AlkylHalide = 1u << 4,
  ArylHalide = 1u << 5,
  Alcohol = 1u << 6,
  Phenol = 1u << 7,
  Ether = 1u << 8,
  Epoxide = 1u << 9,
  Aldehyde = 1u << 10,
  Ketone = 1u << 11,
  Acid = 1u << 12,
  Ester = 1u << 13,
  Amide = 1u << 14,
  AcylHalide = 1u << 15,
  Anhydride = 1u << 16,
  Amine = 1u << 17,
  Nitrile = 1u << 18,
  Nitro = 1u << 19,
  Thiol = 1u << 20,
  Sulfide = 1u << 21,
  Sulfoxide = 1u << 22,
  Sulfone = 1u << 23,
  Carbamate = 1u << 24,
  Boc = 1u << 25,
  TBS = 1u << 26,
  Grignard = 1u << 27,
  Allylic = 1u << 28,
  Benzylic = 1u << 29,
  Conjugated = 1u << 30,
  Enol = 1u << 31
};
using Group = FunctionalGroupBit;
struct FunctionalSite {
  Group group;
  int center, partner = none, extra = none;
  int ring_size = 0;
  bool conjugated = false;
};
struct Stereo {
  int atom, other;
  char descriptor;
};
struct Molecule {
  MolGraph graph{};
  std::string canonical, formula;
  std::vector<Ring> rings;
  std::vector<FunctionalSite> sites;
  std::vector<Stereo> stereo;
  uint32_t groups = 0;
  int charge = 0;
  double mass = 0, logP = 0, bp_c = 0;
  bool has(Group group) const { return (groups & static_cast<uint32_t>(group)) != 0; }
  const FunctionalSite *find(Group group, int center = none) const;
};

std::string_view symbol(int atomic_number);
std::string_view groupName(Group);
MolGraph parseSmiles(std::string_view text);
std::string canonicalSmiles(const MolGraph &);
std::vector<Ring> perceiveRings(MolGraph &);
std::vector<FunctionalSite> classify(const MolGraph &, const std::vector<Ring> &);
std::vector<Stereo> stereochemistry(const MolGraph &);
Molecule perceive(MolGraph);
Molecule perceive(std::string_view);
double crippenLogP(const MolGraph &);
double estimateBoilingPoint(const MolGraph &, const std::vector<FunctionalSite> &);
double aValue(const MolGraph &, int ring_atom, int substituent);
struct Chair {
  bool applicable = false;
  double axial_probability = .5;
  double trans_diaxial_probability = 1;
  double steric_factor = 1;
};
Chair chairDistribution(const Molecule &, int ring_atom, int substituent, int beta = none,
                        double temp_c = 25);
} // namespace chem::organic
