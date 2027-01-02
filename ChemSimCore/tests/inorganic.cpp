#include "v3_lab.hpp"
#include "solvers/acid_base.hpp"
#include "solvers/equilibrium_solver.hpp"
#include "solvers/gas_system.hpp"
#include "solvers/redox_engine.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <numeric>
#include <random>

using namespace chem;
using namespace std;
using doctest::Approx;

namespace {
const RedoxCouple &couple(const Vessel &v, string_view key) {
  for (const auto &c : v.data().redox)
    if (c.id == key)
      return c;
  throw invalid_argument("missing test couple");
}
double molar(const Vessel &v, string_view key) {
  return speciatedMolarity(v, v.mol.registry().require(key));
}
void conserved(const SpeciesAmounts &before, const Vessel &after) {
  FormulaBalance delta;
  for (auto [k, x] : before)
    delta.add(before.registry()[before.registry().require(k)], -x);
  for (auto [k, x] : after.mol) {
    CHECK(x >= 0);
    delta.add(before.registry()[before.registry().require(k)], x);
  }
  CHECK(abs(delta.charge) < 1e-10);
  CHECK(delta.balanced(1e-10));
}
void checkPhase(const Vessel &v, string_view id, double tol = 1e-6) {
  const auto &registry = v.mol.registry();
  const auto &rules = v.data().equilibria;
  const auto it = find_if(rules.begin(), rules.end(), [&](const auto &r) { return r.id == id; });
  REQUIRE(it != rules.end());
  REQUIRE(v.get(id) > 0);
  double product = 1;
  for (auto [component, k] : it->terms)
    if (k < 0)
      product *= pow(activity(v, component, hydrogen(v)), -k);
  CAPTURE(registry[it->product].name);
  CHECK(abs(log(product / it->ksp)) < tol);
}
} // namespace

TEST_SUITE("v3-inorganic") {
  V3_CASE("every generated redox pair balances elements charge and electrons") {
    const auto &data = *s->registry;
    REQUIRE(data.redox.size() >= 35);
    REQUIRE(data.redox.size() <= 45);
    REQUIRE(data.pairs.size() > 100);
    for (const auto &p : data.pairs) {
      CAPTURE(p.id);
      CHECK(p.electrons == lcm(data.redox[p.acceptor].electrons, data.redox[p.donor].electrons));
      FormulaBalance b;
      for (auto [id, k] : p.terms)
        b.add(data.species[id], k);
      CHECK(b.balanced());
    }
  }
  V3_CASE("Fe displaces Cu from sulfate without a spectator change") {
    ml("CuSO4", 2);
    g("Fe", .055845);
    CHECK(n("coating") == Approx(.001));
    CHECK(n("Fe2") == Approx(.001));
    CHECK(n("Cu") == Approx(.001));
    CHECK(n("SO4") == Approx(.002));
  }
  V3_CASE("Mg displaces two Ag ions from nitrate") {
    ml("AgNO3", 3);
    g("Mg", .024305);
    CHECK(n("AgMetal") == Approx(.002));
    CHECK(n("Ag") == Approx(.001));
    CHECK(n("Mg") == Approx(.001));
  }
  V3_CASE("Al and hydrochloric acid use the six electron multiple") {
    ml("HCl-1M", 10);
    g("Al", .026982);
    CHECK(n("Al") == Approx(.001));
    CHECK(n("H2") == Approx(.0015));
    CHECK(n("Cl") == Approx(.01));
    CHECK(n("H") == Approx(.007));
  }
  V3_CASE("Fe acid corrosion produces ferrous ions and hydrogen") {
    ml("HCl-1M", 5);
    g("Fe", .055845);
    CHECK(n("Fe2") == Approx(.001));
    CHECK(n("H2") == Approx(.001));
    CHECK((vessel().hazard & CHEM_FLAMMABLE) != 0);
  }
  V3_CASE("Nickel reduces silver without a pair-specific reaction row") {
    ml("AgNO3", 2);
    g("nickel-metal", .058693);
    CHECK(n("Ni") == Approx(.001));
    CHECK(n("AgMetal") == Approx(.002));
  }
  V3_CASE("Tin transfers two electrons to copper") {
    ml("CuSO4", 2);
    g("tin-metal", .11871);
    CHECK(n("Sn") == Approx(.001));
    CHECK(n("coating") == Approx(.001));
  }
  V3_CASE("Lead in dilute acid cannot supply more hydrogen than its inventory") {
    ml("HCl-1M", 20);
    g("lead-metal", .2072);
    tick();
    CHECK(n("H2") > 0);
    CHECK(n("PbMetal") + n("H2") == Approx(.001));
  }
  V3_CASE("Silver cannot spontaneously displace magnesium") {
    ml("MgSO4", 3);
    g("Ag", .1);
    tick();
    CHECK(n("Ag") == 0);
    CHECK(n("MgMetal") == 0);
  }
  V3_CASE("Chlorine displaces bromide in the headspace budget") {
    ml("chlorine-water-1M", 1);
    ml("KBr", 2);
    CHECK(n("Br2") == Approx(.001));
    CHECK(n("Cl") == Approx(.002));
    CHECK(totalGas(vessel().headspace) == Approx(0));
  }
  V3_CASE("Chlorine displaces iodide in reverse dosing order") {
    ml("KI", 2);
    ml("Cl2-1M", 1);
    CHECK(n("I2") == Approx(.001));
    CHECK(n("Cl") == Approx(.002));
  }
  V3_CASE("Bromine oxidizes iodide but not chloride") {
    ml("KBr", 2);
    ml("NaCl", 1);
    ml("Br2-1M", 1);
    CHECK(n("Cl2") == 0);
    ml("KI", 2);
    CHECK(n("Br") == Approx(.004));
    CHECK(n("I2") == Approx(.001));
  }
  V3_CASE("Ferric ions oxidize iodide without added acid") {
    ml("FeCl3", 2);
    ml("KI", 2);
    CHECK(n("Fe2") == Approx(.002));
    CHECK(n("I2") == Approx(.001));
    CHECK(n("Fe3") == Approx(0));
  }
  V3_CASE("the Nernst logarithm follows the divalent concentration slope") {
    auto &v = vessel();
    v.aqueous = .1;
    v.mol["Zn"] = .01;
    const auto &zn = couple(v, "Zn");
    const double low = reductionPotential(v, zn, 1e-7);
    v.mol["Zn"] = .1;
    const double high = reductionPotential(v, zn, 1e-7);
    CHECK(high == Approx(zn.E0_298));
    CHECK(high - low == Approx(.02958).epsilon(.0001));
    v.temp += 20;
    CHECK(reductionPotential(v, zn, 1e-7) - high == Approx(20 * zn.dE0_dT));
  }
  V3_CASE("activity floors do not supply missing reactants") {
    ml("water", 50);
    auto &v = vessel();
    v.mol["Cu"] = 1e-10;
    v.mol["FeMetal"] = .001;
    const double trace = reductionPotential(v, couple(v, "Cu"), 1e-7);
    v.mol["Cu"] = 0;
    CHECK(reductionPotential(v, couple(v, "Cu"), 1e-7) == Approx(trace));
    v.mol["Cu"] = 1e-10;
    CHECK_FALSE(runRedox(v, 1));
    CHECK(n("coating") == 0);
  }
  V3_CASE("heat comes from formation enthalpies") {
    ml("water", 100);
    auto &v = vessel();
    v.mol["ZnMetal"] = .001;
    v.mol["Cu"] = .001;
    v.mol["SO4"] = .001;
    const auto before = v.mol;
    REQUIRE(runRedox(v, 1));
    CHECK((v.temp - 25) * v.capacity == Approx(218.3));
    conserved(before, v);
  }
  V3_CASE("transport limits instantaneous Arrhenius kinetics") {
    ml("water", 20);
    auto &v = vessel();
    v.mol["FeMetal"] = .001;
    v.mol["Cu"] = .001;
    v.mol["SO4"] = .001;
    REQUIRE(runRedox(v, 1e-6));
    CHECK(n("coating") > 0);
    CHECK(n("coating") <= .001 * 4800e-6);
  }
  V3_CASE("two electron acceptors share scarce metal without overspend") {
    ml("AgNO3", 2);
    ml("CuSO4", 1);
    auto &v = vessel();
    v.mol["ZnMetal"] = .001;
    const auto before = v.mol;
    REQUIRE(runRedox(v, 1));
    CHECK(n("AgMetal") > 0);
    CHECK(n("coating") > 0);
    CHECK(n("AgMetal") + 2 * n("coating") == Approx(.002));
    conserved(before, v);
  }
  V3_CASE("cold concentrated nitrate passivates iron") {
    ml("HNO3", 10);
    g("Fe", .1);
    tick(2);
    CHECK(n("Fe2") == 0);
    CHECK(n("NO2") == 0);
    REQUIRE(vessel().passivation.size() == 1);
  }
  V3_CASE("cold concentrated sulfate passivates aluminium") {
    ml("H2SO4", 10);
    g("Al", .05);
    tick();
    CHECK(n("Al") == 0);
    CHECK(n("SO2") == 0);
    CHECK_FALSE(vessel().passivation.empty());
  }
  V3_CASE("chromium film breaks on heating above the threshold") {
    ml("HNO3", 10);
    g("chromium-metal", .05);
    CHECK(n("Cr") == 0);
    vessel().temp = 60;
    REQUIRE_FALSE(runRedox(vessel(), 1));
    vessel().temp = 61;
    REQUIRE(runRedox(vessel(), 1));
    CHECK(n("Cr") > 0);
    CHECK(vessel().passivation.empty());
  }
  V3_CASE("pitting chloride releases iron from nitrate passivation") {
    ml("HNO3", 10);
    g("Fe", .05);
    ml("NaCl", .02);
    CHECK(n("Fe2") > 0);
    CHECK(n("NO2") > 0);
    CHECK(vessel().passivation.empty());
  }
  V3_CASE("aluminium depassivates during controlled heating") {
    ml("H2SO4", 10);
    g("Al", .05);
    REQUIRE(chemsim_vessel_apply_heat_watts(s, 1, 2100, 1));
    CHECK(n("Al") > 0);
    CHECK(n("SO2") > 0);
  }
  V3_CASE("chloride pitting also breaks the cold sulfate film") {
    ml("H2SO4", 10);
    g("Al", .05);
    tick();
    REQUIRE(n("Al") == 0);
    ml("NaCl", .05);
    CHECK(n("Al") > 0);
    CHECK(n("SO2") > 0);
    CHECK(vessel().passivation.empty());
  }
  V3_CASE("Cu nitrate selectivity uses concentration, not bottle ID") {
    ml("HNO3-1M", 20);
    g("Cu", .1);
    CHECK(n("NO") > 0);
    CHECK(n("NO2") == 0);
    reset();
    ml("nitric-acid", 10);
    g("Cu", .1);
    CHECK(n("NO2") > 0);
    CHECK(n("NO") == 0);
  }
  V3_CASE("permanganate does not oxidize the water solvent at rest") {
    ml("KMnO4", 10);
    ml("water", 50);
    tick(60);
    CHECK(n("MnO4") == Approx(.01));
    CHECK(n("O2") == 0);
  }
  V3_CASE("the three silver halides equilibrate independent of salt order") {
    array<double, 3> first{};
    array<string, 3> salts = {"KBr", "KI", "NaCl"};
    int order = 0;
    do {
      reset();
      ml("AgNO3", 2.5);
      for (const auto &salt : salts)
        ml(salt.c_str(), 1);
      const array<double, 3> solids{n("AgI"), n("AgBr"), n("AgCl")};
      if (!order++)
        first = solids;
      CHECK(solids[0] > solids[1]);
      CHECK(solids[1] > solids[2]);
      for (int i = 0; i < 3; ++i)
        CHECK(abs(first[i] - solids[i]) < 1e-10);
      CHECK(abs(n("Ag") + accumulate(solids.begin(), solids.end(), 0.) - .0025) < 1e-10);
      for (const char *id : {"AgCl", "AgI", "AgBr"})
        checkPhase(vessel(), id);
    } while (next_permutation(salts.begin(), salts.end()));
    CHECK(order == 6);
  }
  V3_CASE("iodide converts a pre-existing AgCl cake to AgI") {
    ml("AgNO3", 1);
    ml("NaCl", 1);
    REQUIRE(n("AgCl") > .00099);
    ml("KI", 2);
    CHECK(n("AgI") > .00099);
    CHECK(n("AgCl") < 1e-12);
    CHECK(n("Cl") == Approx(.001));
  }
  V3_CASE("Ag3PO4 uses the cube of the free silver activity") {
    ml("Na3PO4", 2);
    ml("AgNO3", 6);
    checkPhase(vessel(), "Ag3PO4");
    CHECK(abs(n("P") + n("Ag3PO4") - .002) < 1e-10);
    CHECK(abs(n("Ag") + 3 * n("Ag3PO4") - .006) < 1e-10);
  }
  V3_CASE("Ca3(PO4)2 consumes three calcium to two phosphate") {
    ml("CaCl2", 6);
    ml("Na3PO4", 4);
    checkPhase(vessel(), "Ca3(PO4)2");
    CHECK(abs(n("Ca") + 3 * n("Ca3(PO4)2") - .006) < 1e-10);
    CHECK(abs(n("P") + 2 * n("Ca3(PO4)2") - .004) < 1e-10);
  }
  V3_CASE("phosphate solubility responds to acid without sacrificing calcium") {
    ml("Na3PO4", 2);
    ml("CaCl2", 3);
    ml("HNO3-1M", 20);
    CHECK(n("Ca3(PO4)2") == 0);
    CHECK(n("Ca") == Approx(.003));
    CHECK(n("P") == Approx(.002));
  }
  V3_CASE("the more stable polymorph wins even with an aragonite seed") {
    ml("water", 50);
    auto &v = vessel();
    v.mol["aragonite"] = .001;
    const auto before = v.mol;
    REQUIRE(equilibrate(v).converged);
    CHECK(n("aragonite") == 0);
    CHECK(n("calcite") > .0009);
    checkPhase(v, "calcite");
    conserved(before, v);
  }
  V3_CASE("active-set fallback and semismooth Newton give the same multiphase answer") {
    ml("water", 100);
    auto &v = vessel();
    v.mol["Ag"] = .003;
    v.mol["NO3"] = .003;
    v.mol["I"] = .001;
    v.mol["Cl"] = .003;
    v.mol["Br"] = .001;
    v.mol["K"] = .005;
    auto fallback = v;
    auto a = equilibrate(v), b = equilibrate(fallback, true);
    CHECK(a.converged);
    CHECK(b.converged);
    CHECK(b.active_set);
    for (auto key : {"AgCl", "AgBr", "AgI"})
      CHECK(abs(v.get(key) - fallback.get(key)) < 1e-10);
  }
  V3_CASE("AgCl dissolves in excess ammonia then reprecipitates in acid") {
    ml("AgNO3", 1);
    ml("NaCl", 1);
    ml("NH3-1M", 30);
    CHECK(n("AgCl") < 1e-10);
    CHECK(n("AgN2") > .00095);
    CHECK(molar(vessel(), "AgNH3") > 0);
    ml("HNO3-1M", 50);
    CHECK(n("AgCl") > .00099);
    CHECK(n("AgN2") < 1e-9);
  }
  V3_CASE("a blue gel and excess ligand conserve copper and ammonia") {
    ml("CuSO4", 2);
    ml("NaOH", 4);
    REQUIRE(n("blue") > .00199);
    ml("NH3", 2);
    CHECK(n("blue") < 1e-12);
    CHECK(n("ammine") > .00199);
    CHECK(abs(n("Cu") + n("blue") + n("ammine") - .002) < 1e-10);
    CHECK(abs(n("N") + 4 * n("ammine") - 2 * .9 * .25 / 17.031) < 1e-10);
  }
  V3_CASE("dilute copper speciation contains all four ammine steps") {
    ml("CuSO4", 1);
    ml("NH3-1M", 8);
    for (auto key : {"CuNH3", "CuN2", "CuN3", "ammine"})
      CHECK(molar(vessel(), key) > 0);
    CHECK(abs(balance(vessel(), hydrogen(vessel())).charge) < 1e-10);
  }
  V3_CASE("trace ligand does not invoke a concentrated reagent endpoint") {
    ml("water", 100);
    ml("CuSO4", .001);
    ml("NaOH", 5);
    ml("NH3-1M", .0001);
    CHECK(n("blue") > 9.9e-7);
    CHECK(n("ammine") < 1e-12);
    CHECK(abs(balance(vessel(), hydrogen(vessel())).charge) < 1e-10);
  }
  V3_CASE("excess hydroxide redissolves the trivalent aluminium hydroxide") {
    ml("AlCl3", 1);
    ml("NaOH", 3);
    REQUIRE(n("algel") > .00099);
    ml("NaOH", 4);
    CHECK(n("algel") < 1e-12);
    for (auto key : {"AlOH", "AlOH2", "AlOH3aq", "aluminate"})
      CHECK(molar(vessel(), key) > 0);
    CHECK(abs(n("Al") + n("aluminate") - .001) < 1e-10);
  }
  V3_CASE("zincate and its intermediates respond to hydroxide withdrawal") {
    ml("ZnSO4", 2);
    ml("NaOH", 9);
    for (auto key : {"ZnOH", "ZnOH2", "ZnOH3", "zincate"})
      CHECK(molar(vessel(), key) > 0);
    CHECK(n("zincate") > .00199);
    ml("HCl-1M", 5);
    CHECK(n("zngel") > .00199);
    ml("HCl-1M", 10);
    CHECK(n("zngel") < 1e-10);
  }
  V3_CASE("thiocyanate occupies multiple coordination sites") {
    ml("FeCl3", 1);
    ml("KSCN", 4);
    for (auto key : {"FeSCN", "FeSCN2", "FeSCN3"})
      CHECK(molar(vessel(), key) > 0);
    CHECK(abs(balance(vessel(), hydrogen(vessel())).charge) < 1e-10);
    const double before = molar(vessel(), "FeSCN3");
    ml("water", 50);
    CHECK(molar(vessel(), "FeSCN3") < before);
  }
  V3_CASE("four cobalt chloride steps respond to heat and dilution") {
    ml("CoCl2", 1);
    ml("NaCl", 5);
    for (auto key : {"CoCl", "CoCl2", "CoCl3", "CoCl4"})
      CHECK(molar(vessel(), key) > 0);
    const double cold = n("CoCl4");
    vessel().temp = 70;
    REQUIRE(equilibrate(vessel()).converged);
    CHECK(n("CoCl4") > cold);
    ml("water", 100);
    CHECK(n("CoCl4") < cold);
  }
  V3_CASE("pH bracketing tolerates a vanishing derivative and extreme endpoints") {
    CHECK(brentPH([](double p) { return pow(4.125 - p, 3); }) == Approx(4.125));
    CHECK(brentPH([](double) { return 2.; }) == 16);
    CHECK(brentPH([](double) { return -1.; }) == -2);
  }
  V3_CASE("the phosphate ampholyte follows successive pKa values") {
    ml("H3PO4-1M", 10);
    ml("NaOH", 10);
    CHECK(abs(ph() - 4.67) < .1);
    ml("NaOH", 5);
    CHECK(abs(ph() - 7.199) < .1);
    ml("NaOH", 5);
    CHECK(abs(ph() - 9.77) < .1);
  }
  V3_CASE("ammonium and acetate buffers use their own base charges") {
    ml("NH3-1M", 10);
    ml("HCl-1M", 5);
    CHECK(abs(ph() - 9.25) < .02);
    reset();
    ml("acetic-acid-1M", 10);
    ml("NaOH", 5);
    CHECK(abs(ph() - 4.76) < .02);
  }
  V3_CASE("aquo hydrolysis acidifies Cu more strongly than Fe II") {
    ml("water", 90);
    ml("CuSO4", 10);
    const auto copper = ph();
    reset();
    ml("water", 90);
    ml("FeSO4", 10);
    CHECK(copper < ph());
    CHECK(ph() < 7);
  }
  V3_CASE("activity corrections are opt-in and reversible") {
    ml("HCl-1M", 1);
    ml("water", 99);
    auto &v = vessel();
    CHECK(v.activity == Vessel::Activity::ideal);
    const double ideal = ph();
    v.activity = Vessel::Activity::debye_huckel;
    REQUIRE(equilibrate(v).converged);
    CHECK(ph() > ideal);
    v.activity = Vessel::Activity::ideal;
    REQUIRE(equilibrate(v).converged);
    CHECK(ph() == Approx(ideal));
  }
  V3_CASE("small temperature changes warm-start the previous active basis") {
    ml("CaCl2", 2);
    ml("Na2CO3", 3);
    auto &v = vessel();
    v.temp += .01;
    const auto r = equilibrate(v);
    CHECK(r.converged);
    CHECK(r.warm);
    CHECK(r.iterations < 8);
    checkPhase(v, "calcite");
  }
  V3_CASE("all four soluble gases approach the same equilibrium from either side") {
    const auto &reg = s->registry->species;
    for (auto name : {"CO2", "SO2", "H2S", "NH3gas"}) {
      const auto &gas = reg[reg.require(name)];
      const double transferred = henryTransfer(gas, 298.15, .05, .2, .001, 0, 1e6);
      CHECK(transferred > 0);
      CHECK(transferred < .001);
      CHECK(abs((.001 - transferred) / transferred - gas.henry_cp * 8.314462618 * 298.15 * .25) < 1e-9);
      CHECK(abs(henryTransfer(gas, 298.15, .05, .2, .001 - transferred, transferred, 30)) < 1e-14);
      CHECK(henryTransfer(gas, 298.15, .05, .2, 0, .001, 30) < 0);
    }
  }
  V3_CASE("Henry transfer is invariant under time subdivision") {
    const auto &reg = s->registry->species;
    const auto &gas = reg[reg.require("CO2")];
    double liquid = .001, head = 0;
    for (int i = 0; i < 100; ++i) {
      const auto moved = henryTransfer(gas, 298.15, .05, .15, liquid, head, .01);
      liquid -= moved;
      head += moved;
    }
    CHECK(abs(head - henryTransfer(gas, 298.15, .05, .15, .001, 0, 1)) < 1e-12);
    CHECK(liquid + head == Approx(.001));
  }
  V3_CASE("heating and stirring increase film transfer into clean headspace") {
    const auto &reg = s->registry->species;
    const auto &gas = reg[reg.require("NH3gas")];
    const auto cold = henryTransfer(gas, 298.15, .05, .2, .001, 0, .5);
    CHECK(henryTransfer(gas, 343.15, .05, .2, .001, 0, .5) > cold);
    CHECK(henryTransfer(gas, 298.15, .05, .2, .001, 0, .5, 1) > cold);
    CHECK(henryTransfer(gas, 298.15, .05, .2, .001, 0, 0) == 0);
  }
  V3_CASE("sealed carbon dioxide assay and trap account for distinct fractions") {
    REQUIRE_FALSE(chemsim_vessel_set_sealed(s, 1, 1));
    ml("vinegar", 20);
    g("eggshell", .1);
    const double yield = n("CO2");
    tick(5);
    const auto &v = vessel();
    CHECK(v.dissolved_gas[0] > 0);
    CHECK(abs(v.dissolved_gas[0] + v.headspace[3] - yield) < 1e-10);
    reset(2);
    ChemGasTrapState trap{};
    REQUIRE_FALSE(chemsim_gas_collect_step(s, 1, 2, CHEM_GAS_UPWARD_AIR, 1, &trap));
    CHECK(abs(trap.collected_moles + v.dissolved_gas[0] - yield) < 1e-10);
    CHECK(n("CO2") == yield);
  }
  V3_CASE("the ammonia film conserves analytical nitrogen under a stopper") {
    ml("NH3-1M", 5);
    REQUIRE_FALSE(chemsim_vessel_set_sealed(s, 1, 1));
    tick(.5);
    CHECK(n("NH3gas") > 0);
    CHECK(abs(n("NH3gas") + n("N") - .005) < 1e-10);
  }
  V3_CASE("mixed precipitation and complexation conserve all formula atoms") {
    ml("water", 100);
    auto &v = vessel();
    v.mol["Cl"] = .002;
    v.mol["I"] = .001;
    v.mol["Ag"] = .002;
    v.mol["Na"] = .003;
    v.mol["NO3"] = .002;
    v.mol["N"] = .003;
    v.mol["Cu"] = .001;
    v.mol["SO4"] = .001;
    const auto before = v.mol;
    REQUIRE(equilibrate(v).converged);
    conserved(before, v);
    CHECK(abs(balance(v, hydrogen(v)).charge) < 1e-10);
  }
  V3_CASE("mixed metal sulfides converge at a trace-aluminium phase boundary") {
    auto &v = vessel();
    v.aqueous = .1;
    v.mol["H2O"] = 5;
    for (auto [name, amount] : {pair{"Ag", 8.31764e-6},
                                {"Al", 7.07946e-8},
                                {"Ba", 4.46684e-7},
                                {"Cd", .00371535},
                                {"Cl", .00402021},
                                {"Fe2", .000151356},
                                {"Mn", 6.45654e-5},
                                {"S", .000245471},
                                {"Zn", .000104713}}) {
      v.mol[name] = amount;
      const int z = v.mol.registry()[v.mol.registry().require(name)].charge;
      v.mol[z > 0 ? "NO3" : "Na"] += abs(z) * amount;
    }
    const auto before = v.mol;
    const auto result = equilibrate(v);
    REQUIRE(result.converged);
    CHECK(abs(balance(v, hydrogen(v)).charge) < 1e-10);
    checkPhase(v, "CdS");
    conserved(before, v);
  }
  V3_CASE("randomized active subspaces preserve material and electroneutrality") {
    mt19937 rng(194);
    constexpr string_view keys[] = {"Cu", "Ag",  "Ba",  "Ca", "Cd", "Mn",  "Pb", "Zn",
                                    "Al", "Fe3", "Fe2", "Co", "Mg", "SCN", "N",  "SO4",
                                    "I",  "Cl",  "Br",  "P",  "S",  "C",   "OH", "H"};
    double max_error = 0;
    for (int i = 0; i < 512; ++i) {
      Vessel v(s->registry);
      v.aqueous = .1;
      v.mol["H2O"] = 5.;
      const int count = 2 + rng() % 20;
      for (int j = 0; j < count; ++j) {
        const auto id = v.mol.registry().require(keys[rng() % size(keys)]);
        const double amount = pow(10., -2. - double(rng() % 600) * .01);
        const int z = v.mol.registry()[id].charge;
        v.mol[id] += amount;
        if (z)
          v.mol[z > 0 ? "NO3" : "Na"] += abs(z) * amount;
      }
      CAPTURE(i);
      const auto before = v.mol;
      REQUIRE(equilibrate(v).converged);
      FormulaBalance sum;
      for (auto [name, x] : before)
        sum.add(before.registry()[before.registry().require(name)], -x);
      for (auto [name, x] : v.mol)
        sum.add(before.registry()[before.registry().require(name)], x);
      REQUIRE(sum.balanced(1e-10));
      max_error = max(max_error, abs(balance(v, hydrogen(v)).charge));
    }
    CHECK(max_error < 1e-10);
  }
  V3_CASE("v3 registries and chemistry are identical in the UFS constructor") {
    auto read = [](string path) {
      ifstream f(path);
      return string(istreambuf_iterator<char>(f), {});
    };
    Sim mem(chemsim_create_from_memory(read("data/reagents.json").c_str(), "[]"), chemsim_destroy);
    REQUIRE(mem);
    REQUIRE(mem->registry->pairs.size() == s->registry->pairs.size());
    REQUIRE(mem->registry->equilibria.size() == s->registry->equilibria.size());
    for (auto *instance : {s, mem.get()}) {
      REQUIRE(chemsim_vessel_reset(instance, 1, 25));
      REQUIRE(chemsim_vessel_dose_volume_ml(instance, 1, "AgNO3", 2));
      REQUIRE(chemsim_vessel_dose_volume_ml(instance, 1, "NaCl", 1));
      REQUIRE(chemsim_vessel_dose_volume_ml(instance, 1, "KBr", 1));
      REQUIRE(chemsim_vessel_dose_volume_ml(instance, 1, "NH3-1M", 10));
      REQUIRE(chemsim_vessel_tick(instance, 1, .1, 25, 0));
    }
    CHECK(mem->vessels.at(1).mol == vessel().mol);
    CHECK(mem->vessels.at(1).equilibrium.h == vessel().equilibrium.h);
  }
  V3_CASE("warm moving multiphase vessel ticks fit the 200 microsecond budget") {
    ml("water", 40);
    ml("AgNO3", 2.5);
    ml("KBr", 1);
    ml("KI", 1);
    ml("NaCl", 1);
    ml("CaCl2", 1);
    ml("Na3PO4", 1);
    REQUIRE(n("AgI") > 0);
    REQUIRE(n("Ca3(PO4)2") > 0);
    constexpr int samples = 4096;
    int ok = 1;
    auto start = chrono::steady_clock::now();
    for (int i = 0; i < samples; ++i)
      ok &= chemsim_vessel_tick_controlled(s, 1, 1. / 60., 22 + (i % 30) * .1, 0, 45, 15, .2);
    const double ms = chrono::duration<double, milli>(chrono::steady_clock::now() - start).count() / samples;
    printf("ChemSimCore moving multiphase tick: %.6f ms/vessel (%d Release ticks)\n", ms, samples);
    CHECK(ok == 1);
    CHECK(ms < .2);
    CHECK(isfinite(ph()));
  }
} // suite
