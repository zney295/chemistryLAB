#pragma once
#include "catalog/species_registry.hpp"

namespace chem {
struct Mineral {
  const char *cation, *anion, *solid;
  int ratio;
  double ksp, ml;
  RGB color;
  int morphology;
  double grams_per_mole;
};
inline constexpr RGB white{1, 1, 1}, black{.04f, .04f, .04f};
inline constexpr Mineral minerals[] = {
    {"","","quartz",0,0,22.67,{.88f,.91f,1},4,60.084},
    {"","","pyrite",0,0,23.9,{.77f,.58f,.16f},4,119.975},
    {"","","malachite",0,0,55.28,{.015f,.57f,.22f},3,221.114},
    {"","","hematite",0,0,30.42,{.47f,.072f,.022f},3,159.687},
    {"","","charcoal",0,0,6.67,black,3,12.011},
    {"","","Ag3PO4",0,0,65.8,{1,.84f,.05f},3,418.575},
    {"","","Ca3(PO4)2",0,0,99.,white,3,310.174},
    {"Ag", "I", "AgI", 1, 8.3e-17, 41, {1, 1, .35f}, 4, 234.773},
    {"Ag", "Br", "AgBr", 1, 5e-13, 29, {1, 1, .8f}, 2, 187.772},
    {"Ag", "Cl", "AgCl", 1, 1.8e-10, 26, white, 2, 143.318},
    {"Ba", "SO4", "BaSO4", 1, 1.1e-10, 52, white, 3, 233.388},
    {"Pb", "I", "PbI2", 2, 8e-9, 75, {1, .8f, 0}, CHEM_MORPH_CRYSTALLINE, 461.01},
    {"Pb","S","PbS",1,3e-28,31,black,3,239.26},
    {"Cd","S","CdS",1,8e-27,30,{1,.85f,.04f},3,144.48},
    {"Mn","S","MnS",1,3e-14,22,{1,.58f,.64f},2,87.00},
    {"Zn","S","ZnS",1,2e-25,24,white,3,97.45},
    {"Fe2","OH","Fe(OH)2",2,4.9e-17,27,{.43f,.78f,.51f},1,89.86},
    {"Mg","OH","Mg(OH)2",2,5.6e-12,25,white,2,58.32},
    {"","","Prussian",0,0,480,{.003f,.025f,.23f},2,859.24},
    {"","","NiDMG",0,0,165,{.97f,.015f,.08f},2,288.92},
    {"","","MnO2",0,0,18,{.21f,.085f,.02f},3,86.94},
    {"","","sulfur",0,0,16,{1,.96f,.62f},3,32.06},
    {"Cu", "S", "CuS", 1, 6e-37, 20, black, 3, 95.606},
    {"Fe2", "S", "FeS", 1, 6e-19, 18, black, 3, 87.905},
    {"Ca", "C", "calcite", 1, 3.3e-9, 37, white, 3, 100.087},
    {"Cu", "OH", "blue", 2, 2.2e-20, 29, {.12f, .52f, 1}, 1, 97.56},
    {"Fe3", "OH", "rust", 3, 2.8e-39, 31, {.53f, .19f, .04f}, 2, 106.866},
    {"Al", "OH", "algel", 3, 1e-33, 32, white, 1, 78.003},
    {"Zn", "OH", "zngel", 2, 3e-17, 33, white, 1, 99.394},
    {"", "", "CuO", 0, 0, 12.6, black, 3, 79.545}};
} // namespace chem
