#pragma once
#include "catalog/species_registry.hpp"

namespace chem {
struct Mineral {
  const char *solid;
  double ml;
  RGB color;
  int morphology;
  double grams_per_mole;
};
inline constexpr RGB white{1, 1, 1}, black{.04f, .04f, .04f};
inline constexpr Mineral minerals[] = {
    {"DCU",203.95,white,4,224.35},
    {"quartz",22.67,{.88f,.91f,1},4,60.084},
    {"pyrite",23.9,{.77f,.58f,.16f},4,119.975},
    {"malachite",55.28,{.015f,.57f,.22f},3,221.114},
    {"hematite",30.42,{.47f,.072f,.022f},3,159.687},
    {"charcoal",6.67,black,3,12.011},
    {"Ag3PO4",65.8,{1,.84f,.05f},3,418.575},
    {"Ca3(PO4)2",99.,white,3,310.174},
    {"AgI",41, {1, 1, .35f}, 4, 234.773},
    {"AgBr",29, {1, 1, .8f}, 2, 187.772},
    {"AgCl",26, white, 2, 143.318},
    {"BaSO4",52, white, 3, 233.388},
    {"PbI2",75, {1, .8f, 0}, CHEM_MORPH_CRYSTALLINE, 461.01},
    {"PbS",31,black,3,239.26},
    {"CdS",30,{1,.85f,.04f},3,144.48},
    {"MnS",22,{1,.58f,.64f},2,87.00},
    {"ZnS",24,white,3,97.45},
    {"Fe(OH)2",27,{.43f,.78f,.51f},1,89.86},
    {"Mg(OH)2",25,white,2,58.32},
    {"Prussian",480,{.003f,.025f,.23f},2,859.24},
    {"NiDMG",165,{.97f,.015f,.08f},2,288.92},
    {"MnO2",18,{.21f,.085f,.02f},3,86.94},
    {"sulfur",16,{1,.96f,.62f},3,32.06},
    {"CuS",20, black, 3, 95.606},
    {"FeS",18, black, 3, 87.905},
    {"calcite",37, white, 3, 100.087},
    {"blue",29, {.12f, .52f, 1}, 1, 97.56},
    {"rust",31, {.53f, .19f, .04f}, 2, 106.866},
    {"algel",32, white, 1, 78.003},
    {"zngel",33, white, 1, 99.394},
    {"CuO",12.6, black, 3, 79.545}};
} // namespace chem
