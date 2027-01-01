// Compiled in the private chemistry namespace. Volumes in litres.
double organicVolume(const Vessel& v) {
  return v.get("ester")*.09768 + v.get("hexane")*.086178/.659 + v.get("toluene")*.09214/.867;
}

// P is the total dissolved phosphate pool. Only its PO4(3-) fraction
// contributes to Ksp. Rebalance pH at each trial extent so acid can
// redissolve a precipitate and H3PO4 is not treated as Na3PO4.
void Chemistry::phosphate(const char *metal, const char *solid, int ratio, double ksp) {
  const double deposit = v.get(solid);
  if (!deposit && (!v.get(metal) || !v.get("P"))) return;
  const double a = v.get(metal), b = v.get("P");
  double &cation = n(metal), &pool = n("P");
  auto q = [&](double x) {
    cation = max(0., a - 3*x);
    pool = max(0., b - ratio*x);
    const double h = hydrogen(v);
    const double free = pool / (1 + h/4.5e-13 * (1 + h/6.32e-8 * (1 + h/.00711)));
    return pow(cation/v.aqueous, 3) * pow(free/v.aqueous, ratio);
  };
  const double initial = q(0);
  if ((!deposit && initial <= ksp) || abs(initial-ksp) < ksp*1e-6) return;
  double lo = -deposit, hi = min(a/3, b/ratio);
  for (int i=0; i<56; ++i) {
    const double mid = (lo+hi)*.5;
    if (q(mid) > ksp) lo = mid; else hi = mid;
  }
  const double change = abs(lo) < 1e-14 ? 0. : lo;
  cation = max(0., a-3*change);
  pool = max(0., b-ratio*change);
  if (change == 0) return;
  n(solid) = deposit + change;
  v.record(ratio == 1 ? "3Ag+ + PO4(3-) <=> Ag3PO4(s)" :
                        "3Ca2+ + 2PO4(3-) <=> Ca3(PO4)2(s)");
}

void Chemistry::analytical(double dt) {
  const double L = v.aqueous;
  phosphate("Ag","Ag3PO4",1,1.8e-18);
  phosphate("Ca","Ca3(PO4)2",2,2.0e-29);
  if (v.get("MnO4")) {
    emit(5*react("2MnO4- + 5H2O2 + 6H+ -> 2Mn2+ + 5O2 + 8H2O",
        {{"MnO4",-2},{"peroxide",-5},{"H",-6},{"Mn",2},{"O2",5},{"H2O",8}}),CHEM_OXIDIZER);
    emit(10*react("2MnO4- + 5H2C2O4 + 6H+ -> 2Mn2+ + 10CO2 + 8H2O",
        {{"MnO4",-2},{"oxalic",-5},{"H",-6},{"Mn",2},{"CO2",10},{"H2O",8}}),0);
    // Neutral reduction competes on a slower time scale than the acid pathway.
    if (v.get("H") < 1e-12) {
      emit(3*react("2MnO4- + 3H2O2 -> 2MnO2(s) + 3O2 + 2OH- + 2H2O",
          {{"MnO4",-2},{"peroxide",-3},{"MnO2",2},{"O2",3},{"OH",2},{"H2O",2}}),CHEM_OXIDIZER);
      if (dt>0 && v.get("Fe2"))
        react("MnO4- + 3Fe2+ + 2H2O -> MnO2(s) + 3Fe3+ + 4OH-",
          {{"MnO4",-1},{"Fe2",-3},{"H2O",-2},{"MnO2",1},{"Fe3",3},{"OH",4}},
          0,v.get("MnO4")*(-expm1(-dt*.65)));
    }
  }
  if (v.get("dichromate")) {
    react("Cr2O7(2-) + 6Fe2+ + 14H+ -> 2Cr3+ + 6Fe3+ + 7H2O",
        {{"dichromate",-1},{"Fe2",-6},{"H",-14},{"Cr",2},{"Fe3",6},{"H2O",7}});
    react("Cr2O7(2-) + 3SO3(2-) + 8H+ -> 2Cr3+ + 3SO4(2-) + 4H2O",
        {{"dichromate",-1},{"sulfite",-3},{"H",-8},{"Cr",2},{"SO4",3},{"H2O",4}});
  }
  if (v.get("ClO")) {
    react("ClO- + 2I- + H2O -> I2 + Cl- + 2OH-",
        {{"ClO",-1},{"I",-2},{"H2O",-1},{"I2",1},{"Cl",1},{"OH",2}});
    emit(react("ClO- + Cl- + 2H+ -> Cl2 + H2O",
        {{"ClO",-1},{"Cl",-1},{"H",-2},{"Cl2",1},{"H2O",1}}),CHEM_TOXIC|CHEM_OXIDIZER,{.72f,.83f,.13f});
  }
  if (v.get("Fe3")) {
    react("4Fe3+ + 3[Fe(CN)6]4- -> Fe4[Fe(CN)6]3(s)",
        {{"Fe3",-4},{"ferrocyanide",-3},{"Prussian",1}});
    react("Fe3+ + C6H5OH -> [Fe(OC6H5)]2+ + H+",
        {{"Fe3",-1},{"phenol",-1},{"violet",1},{"H",1}});
    react("Fe3+ + C7H6O3 -> [Fe(C7H5O3)]2+ + H+",
        {{"Fe3",-1},{"salicylic",-1},{"FeSal",1},{"H",1}});
  }
  // Conditional 1:1 formation constant. Stable root avoids cancellation on dilution.
  if ((v.get("Fe3") && v.get("SCN")) || v.get("FeSCN")) {
    const double a=v.get("Fe3")+v.get("FeSCN"), b=v.get("SCN")+v.get("FeSCN");
    const double sum=a+b+L/890.;
    const double x=2*a*b/(sum+sqrt(max(0.,sum*sum-4*a*b)));
    if (abs(x-v.get("FeSCN"))>1e-14) {
      n("Fe3")=a-x; n("SCN")=b-x; n("FeSCN")=x;
      v.record("Fe3+ + SCN- <=> [Fe(SCN)]2+");
    }
  }
  if (v.get("Ni") && v.get("DMG")) {
    react("Ni2+ + 2DMG + 2NH3 -> Ni(DMG-H)2(s) + 2NH4+",
        {{"Ni",-1},{"DMG",-2},{"boundN",2},{"NiDMG",1}},0,(v.get("N")-v.get("boundN"))/2);
    react("Ni2+ + 2DMG + 2OH- -> Ni(DMG-H)2(s) + 2H2O",
        {{"Ni",-1},{"DMG",-2},{"OH",-2},{"NiDMG",1},{"H2O",2}});
  }
  if (v.get("Co") || v.get("CoCl4")) {
    const double co=v.get("Co")+v.get("CoCl4"), cl=v.get("Cl")+4*v.get("CoCl4");
    const double k=.003*exp(clamp(.067*(v.temp-25),-15.,15.));
    double lo=0, hi=min(co,cl/4);
    for (int i=0;i<48;++i) {
      const double x=(lo+hi)/2, c=(cl-4*x)/L;
      if (x<k*(co-x)*c*c*c*c) lo=x; else hi=x;
    }
    if (abs(lo-v.get("CoCl4"))>1e-12) {
      if ((lo>co/2)!=(v.get("CoCl4")>co/2)) v.record("Co2+ + 4Cl- <=> [CoCl4]2-");
      n("CoCl4")=lo; n("Cl")=cl-4*lo; n("Co")=co-lo;
    }
  }
  if (v.get("I2") || v.get("Iorg") || v.get("starchI")) {
    // Re-pool bound and extracted iodine before repartitioning or reduction.
    const double previous=v.get("starchI"), extracted=v.get("Iorg");
    n("I2")+=previous+extracted; n("starch")+=previous;
    n("starchI")=n("Iorg")=0;
    react("I2 + 2S2O3(2-) -> 2I- + S4O6(2-)",
        {{"I2",-1},{"thio",-2},{"I",2},{"tetrathionate",1}});
    const double bound=min(v.get("starch"),v.get("I2"));
    n("I2")-=bound; n("starch")-=bound; n("starchI")=bound;
    const double phase=organicVolume(v)*80;
    n("Iorg")=v.get("I2")*phase/(L+phase);
    n("I2")-=v.get("Iorg");
    if (bound>previous+1e-14) v.record("I2 + (C6H10O5)n -> (C6H10O5)n.I2");
    if (v.get("Iorg")>extracted+1e-14) v.record("I2(aq) <=> I2(org)");
  }
  if (v.get("H")) {
    emit(react("S2O3(2-) + 2H+ -> S(s) + SO2 + H2O",
         {{"thio",-1},{"H",-2},{"sulfur",1},{"SO2",1},{"H2O",1}}),CHEM_TOXIC);
    emit(react("SO3(2-) + 2H+ -> SO2 + H2O",
         {{"sulfite",-1},{"H",-2},{"SO2",1},{"H2O",1}}),CHEM_TOXIC);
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
  if (v.get("Cu")) {
    react("Mg + Cu2+ -> Mg2+ + Cu",{{"MgMetal",-1},{"Cu",-1},{"Mg",1},{"coating",1}});
    react("Fe + Cu2+ -> Fe2+ + Cu",{{"FeMetal",-1},{"Cu",-1},{"Fe2",1},{"coating",1}});
    react("2Al + 3Cu2+ -> 2Al3+ + 3Cu",{{"AlMetal",-2},{"Cu",-3},{"Al",2},{"coating",3}});
  }
  if (v.get("Ag") && v.get("CuMetal"))
    react("Cu + 2Ag+ -> Cu2+ + 2Ag",{{"CuMetal",-1},{"Ag",-2},{"Cu",1},{"AgMetal",2}});
  if (v.get("H")) {
    emit(react("Mg + 2H+ -> Mg2+ + H2",{{"MgMetal",-1},{"H",-2},{"Mg",1},{"H2",1}}),CHEM_FLAMMABLE);
    emit(react("Fe + 2H+ -> Fe2+ + H2",{{"FeMetal",-1},{"H",-2},{"Fe2",1},{"H2",1}}),CHEM_FLAMMABLE);
    emit(3*react("2Al + 6H+ -> 2Al3+ + 3H2",{{"AlMetal",-2},{"H",-6},{"Al",2},{"H2",3}}),CHEM_FLAMMABLE);
  }
}
