#include "solvers/chemistry.hpp"
#include "solvers/acid_base.hpp"
#include "solvers/thermal_phase.hpp"
#include <cmath>

using namespace std;
namespace chem {
void Chemistry::analytical() {
  if (v.get("Fe3")) {
    react("4Fe3+ + 3[Fe(CN)6]4- -> Fe4[Fe(CN)6]3(s)",
        {{"Fe3",-4},{"ferrocyanide",-3},{"Prussian",1}});
    react("Fe3+ + C6H5OH -> [Fe(OC6H5)]2+ + H+",
        {{"Fe3",-1},{"phenol",-1},{"violet",1},{"H",1}});
    react("Fe3+ + C7H6O3 -> [Fe(C7H5O3)]2+ + H+",
        {{"Fe3",-1},{"salicylic",-1},{"FeSal",1},{"H",1}});
  }
  if (v.get("Ni") && v.get("DMG")) {
    react("Ni2+ + 2DMG + 2NH3 -> Ni(DMG-H)2(s) + 2NH4+",
        {{"Ni",-1},{"DMG",-2},{"boundN",2},{"NiDMG",1}},0,(v.get("N")-v.get("boundN"))/2);
    react("Ni2+ + 2DMG + 2OH- -> Ni(DMG-H)2(s) + 2H2O",
        {{"Ni",-1},{"DMG",-2},{"OH",-2},{"NiDMG",1},{"H2O",2}});
  }
  if (v.get("bicarb") && v.get("C")) {
    auto release=[&](const char* acid,const char* bound,double count,const char* eq) {
      const double x=react(eq,{{"C",-1},{"bicarb",-1},{"CO2",1},{"H2O",1},{bound,1}},0,
          count*v.get(acid)-v.get(bound));
      emit(x,0);
    };
    emit(react("H+ + HCO3- -> CO2 + H2O",{{"H",-1},{"C",-1},{"bicarb",-1},{"CO2",1},{"H2O",1}}),0);
    release("Ac","boundAc",1,"CH3COOH + HCO3- -> CH3COO- + CO2 + H2O");
    release("citric","citEq",3,"C6H8O7 + 3HCO3- -> C6H5O7(3-) + 3CO2 + 3H2O");
    release("oxalic","oxEq",2,"H2C2O4 + 2HCO3- -> C2O4(2-) + 2CO2 + 2H2O");
    release("salicylic","salEq",1,"C7H6O3 + HCO3- -> C7H5O3- + CO2 + H2O");
  }
}

void Chemistry::partitionIodine(double previous,double extracted) {
  if (!v.get("I2")) return;
  const double bound=min(v.get("starch"),v.get("I2"));
  n("I2")-=bound;
  n("starch")-=bound;
  n("starchI")=bound;
  const double phase=organicVolume(v)*80;
  n("Iorg")=v.get("I2")*phase/(v.aqueous+phase);
  n("I2")-=v.get("Iorg");
  if (bound>previous+1e-14) v.record("I2 + (C6H10O5)n -> (C6H10O5)n.I2");
  if (v.get("Iorg")>extracted+1e-14) v.record("I2(aq) <=> I2(org)");
}
} // namespace chem
