#include "v3_lab.hpp"
#include "organic/mol_graph.hpp"
#include "organic/organic_rewriter.hpp"
#include "optics/organic_spectroscopy.hpp"
#include "solvers/thermal_phase.hpp"
#include "solvers/separation.hpp"
#include <json.hpp>
#include <chrono>
#include <fstream>
#include <set>
#include <stdexcept>

using namespace chem::organic;
using namespace std;
namespace {
char descriptor(string_view text) {
  auto m = perceive(text);
  REQUIRE(m.stereo.size() == 1);
  return m.stereo[0].descriptor;
}
string canonical(string_view text) {
  return canonicalSmiles(parseSmiles(text));
}
Chair esterChair(string_view text, double t = 25) {
  auto m = perceive(text);
  const auto site = m.find(Group::Ester);
  REQUIRE(site);
  const auto &g = m.graph;
  int c = g.neighbor(site->extra, g.neighbor(site->extra, 0) == site->center ? 1 : 0);
  return chairDistribution(m, c, site->extra, none, t);
}
} // namespace
TEST_SUITE("v3-organic") {
  TEST_CASE("SMILES organic subset, double and triple bonds, Hill formula and mass") {
    const auto m = perceive("NC(C#N)C(=O)O");
    CHECK(m.graph.count == 7);
    CHECK(m.graph.edges == 6);
    CHECK(m.formula == "C3H4N2O2");
    CHECK(m.mass == doctest::Approx(100.077).epsilon(.0001));
    CHECK(m.has(Group::Nitrile));
    CHECK(m.has(Group::Acid));
  }
  TEST_CASE("Bracket isotopes, class, charge, explicit hydrogen and disconnected salts") {
    auto m = perceive("[13CH3:7][NH3+].[Cl-]");
    CHECK(m.charge == 0);
    CHECK(m.formula == "CH6ClN");
    CHECK(m.graph.atoms[0].atom_class == 7);
    CHECK(m.graph.atoms[0].isotope == 13);
    CHECK(m.canonical == canonical("[Cl-].[NH3+][13CH3:7]"));
    CHECK(perceive("[2H]O[2H]").mass == doctest::Approx(19.999));
  }
  TEST_CASE("SMILES rejects dangling syntax, broken valence and unknown symbols") {
    for (auto s : {"", "C.", "C..C", "C(", "C()", "C)", "C1C", "C11", "C=1CC-1", "O==C", "C#",
                   "C(C)(C)(C)(C)C", "[13CX]", "Xx", "C%1", "Cc", "[CH5]", "[C@H]O", "c1ccc1"}) {
      CAPTURE(s);
      CHECK_THROWS(perceive(s));
    }
  }
  TEST_CASE("The 64 atom mask has a defined top bit, larger inputs are rejected") {
    auto m = perceive(string(64, 'C'));
    CHECK(m.graph.count == 64);
    CHECK(m.graph.fragment(63) == ~uint64_t{0});
    CHECK(m.formula == "C64H130");
    CHECK_THROWS_AS(parseSmiles(string(65, 'C')), length_error);
  }
  TEST_CASE("CANGEN agrees on different traversals and keeps constitutional isomers separate") {
    CHECK(canonical("CC(O)C") == canonical("OC(C)C"));
    CHECK(canonical("CCC(=O)O") == canonical("O=C(O)CC"));
    CHECK(canonical("C(C)(C)(C)C") == canonical("CC(C)(C)C"));
    CHECK(canonical("OCC") != canonical("COC"));
    CHECK(canonical("CCO") == canonical("[CH3][CH2]O"));
  }
  TEST_CASE("Canonical branch and ring numbering round trips including percent labels") {
    for (auto s : {"C%11CCCC%11", "CC1CCC(C(C)C)CC1", "CC(C)(C)OC(=O)NCC", "ClC1=CC=C(F)C=C1",
                   "C12C3C4C1C5C2C3C45", "C1CC2(C1)CC2", "C1CCC2CCCCC2C1", "C.C1CC1.N"}) {
      auto m = perceive(s);
      CAPTURE(s);
      CHECK(canonical(m.canonical) == m.canonical);
      CHECK(perceive(m.canonical).formula == m.formula);
    }
  }
  TEST_CASE("Horton GF(2) independent minimum cycle basis on fused, bridged and spiro rings") {
    auto cubane = perceive("C12C3C4C1C5C2C3C45");
    REQUIRE(cubane.rings.size() == 5);
    for (const auto &r : cubane.rings)
      CHECK(r.size == 4);
    auto spiro = perceive("C1CC2(C1)CC2");
    REQUIRE(spiro.rings.size() == 2);
    CHECK(spiro.rings[0].size == 3);
    CHECK(spiro.rings[1].size == 4);
    CHECK(spiro.graph.atoms[2].ring_size == 3);
    CHECK(perceive("C1CC2CCC1C2").rings.size() == 2);
  }
  TEST_CASE("Huckel perception unifies Kekule, pyrrolic lone pairs and fused arenes") {
    CHECK(canonical("C1=CC=CC=C1") == canonical("c1ccccc1"));
    CHECK(canonical("C1=CC=CN1") == canonical("c1cc[nH]c1"));
    CHECK(canonical("N1=CC=CC=C1") == canonical("n1ccccc1"));
    CHECK(canonical("C1=CC=CO1") == canonical("c1ccoc1"));
    CHECK(canonical("C1=CC2=CC=CC=C2C=C1") == canonical("c1ccc2ccccc2c1"));
    CHECK_FALSE(perceive("C1=CC=C1").has(Group::Arene));
    CHECK_FALSE(perceive("C1=CC=CCC1").has(Group::Arene));
    CHECK_FALSE(perceive("C1=CC=CC=CC=C1").has(Group::Arene));
  }
  TEST_CASE("CIP atomic number and sphere expansion distinguish alanine enantiomers") {
    CHECK(descriptor("N[C@@H](C)C(=O)O") == 'S');
    CHECK(descriptor("N[C@H](C)C(=O)O") == 'R');
    CHECK(canonical("N[C@@H](C)C(=O)O") == canonical("C[C@H](N)C(O)=O"));
    CHECK(canonical("F[C@](Cl)(Br)I") != canonical("F[C@@](Cl)(Br)I"));
    CHECK(perceive("F[C@](F)(Br)I").stereo.empty());
  }
  TEST_CASE("CIP mass order is subordinate to connectivity and distinguishes isotopes") {
    CHECK(descriptor("[2H][C@H](F)Cl") != descriptor("[2H][C@@H](F)Cl"));
    CHECK(descriptor("[13CH3][C@H](C)O") != descriptor("C[C@H]([13CH3])O"));
    CHECK(descriptor("[13CH3][C@H](CO)F") == descriptor("C[C@H](CO)F"));
  }
  TEST_CASE("CIP slash orientation follows high-priority neighbors and reversed traversal") {
    CHECK(descriptor("F/C=C/F") == 'E');
    CHECK(descriptor("F/C=C\\F") == 'Z');
    CHECK(descriptor("F/C(Cl)=C/F") == 'Z');
    CHECK(canonical("F/C=C/F") == canonical("F\\C=C\\F"));
    CHECK(canonical("Cl/C=C/F") == canonical("F/C=C/Cl"));
    CHECK(perceive("C/C=C").stereo.empty());
    CHECK(perceive("C/C=C(C)/C").stereo.empty());
    CHECK_THROWS(perceive("F/C(/Cl)=C(/F)/Cl"));
  }
  TEST_CASE("CIP Rule 3 ranks like connectivity with Z and E double bonds") {
    CHECK(descriptor("C[C@H](F)CO") == 'S');
    auto a = perceive("F[C@H](/C=C/C)/C=C\\C");
    auto b = perceive("F[C@H](/C=C\\C)/C=C/C");
    REQUIRE(a.stereo.size() == 3);
    REQUIRE(b.stereo.size() == 3);
    CHECK(a.stereo.back().descriptor != b.stereo.back().descriptor);
  }
  TEST_CASE("Local chirality is stable when the root is the stereocenter") {
    CHECK(canonical("[C@H](F)(Cl)Br") == canonical("F[C@@H](Cl)Br"));
    CHECK(descriptor("[C@H](F)(Cl)Br") == descriptor(canonical("[C@H](F)(Cl)Br")));
    CHECK(canonical("N[C@TH2H](C)C(=O)O") == canonical("N[C@@H](C)C(=O)O"));
  }
  TEST_CASE("Every one of the 32 functional site bits is discovered structurally") {
    const char *examples[] = {"CC",
                              "C=C",
                              "C#C",
                              "c1ccccc1",
                              "CCBr",
                              "Clc1ccccc1",
                              "CO",
                              "Oc1ccccc1",
                              "COC",
                              "C1CO1",
                              "CC=O",
                              "CC(=O)C",
                              "CC(=O)O",
                              "CC(=O)OC",
                              "CC(=O)NC",
                              "CC(=O)Cl",
                              "CC(=O)OC(=O)C",
                              "CN",
                              "CC#N",
                              "C[N+](=O)[O-]",
                              "CS",
                              "CSC",
                              "CS(=O)C",
                              "CS(=O)(=O)C",
                              "COC(=O)N",
                              "CC(C)(C)OC(=O)NC",
                              "CO[Si](C)(C)C(C)(C)C",
                              "C[Mg]Br",
                              "CC=C",
                              "Cc1ccccc1",
                              "C=CC=O",
                              "C=CO"};
    set<string_view> names;
    for (unsigned i = 0; i < size(examples); ++i) {
      const auto group = static_cast<Group>(1u << i);
      auto m = perceive(examples[i]);
      CAPTURE(examples[i]);
      CHECK(m.has(group));
      REQUIRE(m.find(group));
      CHECK(names.insert(groupName(group)).second);
    }
    CHECK(names.size() == 32);
  }
  TEST_CASE("Acids, amides and protected groups do not expose spurious alcohols or amines") {
    CHECK_FALSE(perceive("O=C(O)C").has(Group::Alcohol));
    CHECK_FALSE(perceive("CC(=O)NC").has(Group::Amine));
    CHECK_FALSE(perceive("CC(C)(C)OC(=O)NCC").has(Group::Amine));
    CHECK_FALSE(perceive("CCO[Si](C)(C)C(C)(C)C").has(Group::Alcohol));
    CHECK_FALSE(perceive("CC(=O)Cl").has(Group::AlkylHalide));
  }
  TEST_CASE("Functional sites specify the affected ring and conjugation for carbonyls") {
    auto m = perceive("O=C1C=CCC1");
    const auto s = m.find(Group::Ketone);
    REQUIRE(s);
    CHECK(s->ring_size == 5);
    CHECK(s->conjugated);
    CHECK(m.graph.atoms[s->partner].z == 8);
    CHECK_FALSE(perceive("O=C1CCC1").find(Group::Ketone)->conjugated);
  }
  TEST_CASE("Chair inversion uses Boltzmann populations for cis and trans 4-tert-butyl esters") {
    auto trans = esterChair("CC(=O)O[C@H]1CC[C@H](C(C)(C)C)CC1");
    auto cis = esterChair("CC(=O)O[C@H]1CC[C@@H](C(C)(C)C)CC1");
    REQUIRE(trans.applicable);
    CHECK(trans.axial_probability < .001);
    CHECK(cis.axial_probability > .999);
    CHECK(cis.steric_factor < .2 * trans.steric_factor);
    CHECK(esterChair("CC(=O)O[C@H]1CC[C@H](C(C)(C)C)CC1", 90).axial_probability > trans.axial_probability);
  }
  TEST_CASE("Cyclic E2 requires an accessible axial hydrogen opposite the leaving group") {
    auto a = perceive("Br[C@H]1[C@H](C)CCCC1"), b = perceive("Br[C@H]1[C@@H](C)CCCC1");
    auto x = chairDistribution(a, 1, 0, 2), y = chairDistribution(b, 1, 0, 2);
    CHECK((x.trans_diaxial_probability == 0) != (y.trans_diaxial_probability == 0));
    CHECK(chairDistribution(a, 1, 0, 7).trans_diaxial_probability > 0);
    CHECK(chairDistribution(b, 1, 0, 7).trans_diaxial_probability > 0);
  }
  TEST_CASE("Wildman-Crippen estimates include implicit and explicitly bonded hydrogen") {
    CHECK(perceive("CCO").logP == doctest::Approx(-.0014));
    CHECK(perceive("c1ccccc1").logP == doctest::Approx(1.6866));
    CHECK(perceive("c1ccc2ccccc2c1").logP == doctest::Approx(2.8398));
    CHECK(perceive("Oc1ccccc1").logP == doctest::Approx(1.3922));
    CHECK(perceive("O=C(O)c1ccccc1").logP == doctest::Approx(1.3848));
    CHECK(perceive("[H]OCC").logP == doctest::Approx(perceive("CCO").logP));
  }
  TEST_CASE("Joback and Stein-Brown group estimates respect size and hydrogen bonding") {
    CHECK(perceive("CCO").bp_c == doctest::Approx(65.138).epsilon(1e-4));
    CHECK(perceive("CCO").bp_c > perceive("COC").bp_c);
    CHECK(perceive("CCCCCC").bp_c > perceive("CCCC").bp_c);
    CHECK(perceive("CC(=O)O").bp_c > perceive("CC=O").bp_c);
    CHECK(isfinite(perceive(string(64, 'C')).bp_c));
  }
} // TEST_SUITE

TEST_SUITE("v3-organic") {
  V3_CASE("Condition intervals are inclusive and reject outside T, pH and pressure") {
    chem::Conditions c;
    chem::ConditionRule rule;
    rule.temp_c = {25, 80};
    rule.ph = {7, 8};
    rule.pressure_atm = {1, 3};
    CHECK(rule.matches(c, vessel(), 1));
    c.temp_c = 24.99;
    CHECK_FALSE(rule.matches(c, vessel(), 1));
    c.temp_c = 80;
    c.pressure_atm = 3.1;
    CHECK_FALSE(rule.matches(c, vessel(), 1));
    c.pressure_atm = 3;
    c.ph = 8;
    CHECK(rule.matches(c, vessel(), 1));
    c.ph = 8.001;
    CHECK_FALSE(rule.matches(c, vessel(), 1));
  }
  V3_CASE("UV, inert gas and anhydrous predicates can require either truth value") {
    chem::ConditionRule rule;
    rule.anhydrous = true;
    rule.uv_light = true;
    rule.inert_atmosphere = true;
    auto matches = [&] { return rule.matches(chem::conditions(vessel()), vessel(), 1); };
    CHECK_FALSE(matches());
    vessel().uv_light = true;
    CHECK_FALSE(matches());
    vessel().atmosphere = chem::argon;
    CHECK(matches());
    vessel().atmosphere = chem::nitrogen;
    CHECK(matches());
    ml("H2O", 1);
    CHECK_FALSE(matches());
    rule.anhydrous = false;
    CHECK(matches());
    rule.uv_light = false;
    CHECK_FALSE(matches());
  }
  V3_CASE("The same rule can allow distinct solvents and apparatus modes") {
    chem::ConditionRule rule;
    rule.solvent_classes = chem::polar_aprotic | chem::nonpolar;
    rule.apparatus_modes = (1u << chem::reflux) | (1u << chem::distill_frac);
    for (unsigned mask : {1u, 2u, 4u})
      for (int mode = 0; mode <= 3; ++mode) {
        chem::Conditions c;
        c.solvents = mask;
        c.apparatus = mode;
        const bool enabled = mask != 1 && (mode == 1 || mode == 3);
        CHECK(rule.matches(c, vessel(), 1) == enabled);
      }
  }
  V3_CASE("Required catalysts gate a path, optional catalysts reduce its activation energy") {
    chem::Pathway p;
    p.kinetics = {1e6, 45000};
    const auto &reg = vessel().mol.registry();
    p.when.catalysts_required = {reg.require("H")};
    p.when.catalysts_optional = {{reg.require("SO4"), -4000}};
    chem::Conditions c;
    CHECK(p.rate(c, vessel(), 1) == 0);
    vessel().mol["H"] = .01;
    const double k = p.rate(c, vessel(), 1);
    CHECK(k > 0);
    vessel().mol["SO4"] = .005;
    CHECK(p.rate(c, vessel(), 1) / k == doctest::Approx(exp(4000. / (8.314462618 * 298.15))));
    CHECK(vessel().get("H") == .01);
  }
  V3_CASE("Minimum equivalents are ratios to the reacting substrate") {
    chem::ConditionRule r;
    r.min_eq = {{vessel().mol.registry().require("OH"), 2}};
    vessel().mol["OH"] = .03;
    CHECK(r.matches({}, vessel(), .015));
    CHECK_FALSE(r.matches({}, vessel(), .01501));
  }
  TEST_CASE("Arrhenius factors act in kelvin and activation shifts have energy units") {
    const chem::Arrhenius k{3.5e5, 37500};
    CHECK(k.rate(25) == doctest::Approx(3.5e5 * exp(-37500. / (8.314462618 * 298.15))));
    CHECK(k.rate(60) > k.rate(25));
    CHECK(k.rate(25, -1000, .2, 3, .5) == doctest::Approx(.3 * k.rate(25, -1000)));
    CHECK(k.rate(-273.15) == 0);
    CHECK(isfinite(k.rate(25, -1e8)));
  }
  TEST_CASE("Competing semi-implicit pathways cannot overdraw the common pool") {
    for (double dt : {0., 1e-8, .01, 1., 1e4, 1e12}) {
      const double a = chem::competitiveExtent(3, 2, 5, dt), b = chem::competitiveExtent(3, 3, 5, dt);
      CHECK(a + b <= 3.);
      CHECK(a + b == doctest::Approx(3 - 3 / (1 + 5 * dt)));
      CHECK(3 * a == doctest::Approx(2 * b));
    }
  }
  V3_CASE("Declarative inorganic exceptions use the shared activation engine") {
    auto &v = vessel();
    v.mol["peroxide"] = .02;
    CHECK(chem::runSpecials(v, chem::Stage::peroxide, 10) == 0);
    v.temp = 65;
    CHECK(chem::runSpecials(v, chem::Stage::peroxide, 1) > 0);
    const double partial = v.get("O2");
    CHECK(partial < .01);
    v.mol["I"] = .01;
    CHECK(chem::runSpecials(v, chem::Stage::peroxide, 0) > 0);
    CHECK(v.get("O2") == doctest::Approx(.01));
    CHECK(v.get("I") == .01);
    CHECK(v.get("peroxide") == doctest::Approx(0));
  }
}

namespace {
struct Synthesis : V3Lab {
  Vessel &mix(initializer_list<pair<const char *, double>> feed, double temp = 25) {
    reset();
    auto &v = vessel();
    v.aqueous = .01;
    v.temp = temp;
    for (auto [id, millimoles] : feed)
      v.mol[id] = millimoles * .001;
    return v;
  }
  double amount(string_view text) { return amountOf(vessel(), text); }
  void advance(double dt = 1.) {
    auto &v = vessel();
    const auto possible = pathways(v);
    REQUIRE_FALSE(possible.empty());
    for (auto &t : possible) {
      CAPTURE(t.path->id);
      CHECK(t.balanced(v));
    }
    reactOrganic(v, dt);
    for (auto [_, x] : v.mol)
      CHECK(x >= 0);
  }
  double rate(string_view name) {
    double sum = 0;
    for (auto &t : pathways(vessel()))
      if (t.path->graph_template == name)
        sum += t.rate;
    return sum;
  }
};
#define SYNTH(name) TEST_CASE_FIXTURE(Synthesis, name)
} // namespace
TEST_SUITE("v3-organic") {
  SYNTH("DMSO favors bimolecular substitution with Walden inversion") {
    mix({{"DMSO", 50}, {"2-bromobutane", 1}, {"OH", 2}});
    CHECK(rate("SN2") > rate("E2"));
    CHECK(rate("SN1") == 0);
    advance();
    CHECK(amount("C[C@@H](O)CC") > 0);
    CHECK(amount("C[C@H](O)CC") == 0);
    CHECK(n("Br") + n("2-bromobutane") == doctest::Approx(.001));
    CHECK(n("Br") + n("OH") == doctest::Approx(.002));
  }
  SYNTH("DMF and iodide support a new SN2 product absent from the original catalog") {
    mix({{"DMF", 50}, {"1-bromopropane", 1}, {"I", 1}});
    advance();
    CHECK(amount("CCCI") > 0);
    CHECK(amount("CCCI") == doctest::Approx(n("Br")));
    CHECK(vessel().products.contains(canonical("ICCC")));
    CHECK(n("I") + amount("CCCI") == doctest::Approx(.001));
  }
  SYNTH("Protic solvolysis racemizes a secondary halide while E1 competes") {
    mix({{"H2O", 100}, {"2-bromobutane", 1}});
    CHECK(rate("SN1") > rate("E1"));
    CHECK(rate("E1") > 0);
    advance();
    CHECK(amount("C[C@H](O)CC") > 0);
    CHECK(amount("C[C@H](O)CC") == doctest::Approx(amount("C[C@@H](O)CC")));
    CHECK(amount("CC=CC") > amount("C=CCC"));
    CHECK(n("H") == doctest::Approx(n("Br")));
  }
  SYNTH("A tertiary substrate cannot undergo backside attack or yield artificial stereoisomers") {
    mix({{"H2O", 80}, {"tert-butyl-bromide", 1}, {"OH", 1}});
    CHECK(rate("SN2") == 0);
    advance();
    CHECK(n("tert-butanol") > 0);
    CHECK(amount("CC(C)(C)O") == doctest::Approx(n("tert-butanol")));
  }
  SYNTH("Temperature reverses SN2 and E2 dominance for the same secondary halide") {
    auto &v = mix({{"DMSO", 50}, {"2-bromobutane", 1}, {"NaOEt", 2}});
    CHECK(rate("SN2") > rate("E2"));
    v.temp = 90;
    CHECK(rate("E2") > rate("SN2"));
    advance();
    CHECK(amount("CC=CC") > amount("C[C@@H](OCC)CC"));
  }
  SYNTH("Ethoxide favors Zaitsev while tBuOK and LDA favor Hofmann") {
    for (const char *base : {"NaOEt", "tBuOK", "LDA"}) {
      CAPTURE(base);
      mix({{"THF", 50}, {"2-bromobutane", 1}, {base, 1}}, 65);
      advance();
      CHECK((amount("CC=CC") > amount("C=CCC")) == (string_view(base) == "NaOEt"));
      CHECK(amount("C=CCC") > 0);
    }
  }
  SYNTH("Trans-diaxial E2 blocks the substituted alkene in the trans ring isomer") {
    mix({{"cis-2-methylcyclohexyl-bromide", 1}, {"NaOEt", 1}});
    const double accessible = rate("E2");
    advance();
    CHECK(amount("CC1=CCCCC1") > 0);
    mix({{"trans-2-methylcyclohexyl-bromide", 1}, {"NaOEt", 1}});
    CHECK(rate("E2") < .1 * accessible);
    advance();
    CHECK(amount("CC1=CCCCC1") == 0);
    CHECK(n("EtOH") > 0);
  }
  SYNTH("A limiting shared base is rationed between simultaneous substrates and sites") {
    auto &v = mix({{"THF", 10}, {"1-bromopropane", 1}, {"2-bromobutane", 1}, {"NaOEt", .01}});
    advance(1e8);
    CHECK(n("1-bromopropane") < .001);
    CHECK(n("2-bromobutane") < .001);
    CHECK(n("NaOEt") == doctest::Approx(0));
    CHECK(n("Na") == doctest::Approx(.00001));
    CHECK(n("Br") == doctest::Approx(.00001));
    CHECK(v.products.size() >= 3);
  }
  SYNTH("Dark addition of HBr places bromine on the more substituted carbon") {
    mix({{"THF", 10}, {"1-hexene", 1}, {"HBr", 1}});
    advance();
    CHECK(amount("CC(Br)CCCC") > 0);
    CHECK(amount("CCCCCCBr") == 0);
  }
  SYNTH("UV and two different radical initiators select anti-Markovnikov addition") {
    for (const char *mode : {"uv", "peroxide", "ROOR"}) {
      auto &v = mix({{"THF", 10}, {"1-hexene", 1}, {"HBr", 1}});
      if (string_view(mode) == "uv")
        v.uv_light = true;
      else
        v.mol[mode] = .0001;
      advance();
      CHECK(amount("CCCCCCBr") > 0);
      CHECK(amount("CC(Br)CCCC") == 0);
      CHECK(n("1-hexene") + amount("CCCCCCBr") == doctest::Approx(.001));
    }
  }
  SYNTH("Dry PCC stops primary alcohol oxidation at an aldehyde") {
    mix({{"DCM", 30}, {"propanol", 1}, {"PCC", 3}});
    advance();
    CHECK(amount("CCC=O") > 0);
    CHECK(amount("CCC(=O)O") == 0);
    CHECK(n("PCCred") == doctest::Approx(amount("CCC=O")));
  }
  SYNTH("Water changes the PCC product from aldehyde to carboxylic acid") {
    mix({{"DCM", 30}, {"H2O", 10}, {"propanol", 1}, {"PCC", 3}});
    advance();
    CHECK(amount("CCC(=O)O") > 0);
    CHECK(amount("CCC=O") == 0);
    CHECK(n("PCCred") == doctest::Approx(2 * amount("CCC(=O)O")));
  }
  SYNTH("Secondary oxidation gives a ketone and tertiary alcohol is unreactive") {
    mix({{"isopropanol", 1}, {"tert-butanol", 2}, {"PCC", 3}});
    advance();
    CHECK(n("acetone") > 0);
    CHECK(n("tert-butanol") == .002);
  }
  SYNTH("Permanganate oxidizes primary alcohols to acids and produces manganese dioxide") {
    mix({{"propanol", 1}, {"H2O", 50}, {"MnO4", 3}});
    advance();
    CHECK(amount("CCC(=O)O") > 0);
    CHECK(n("MnO2") == doctest::Approx(4. / 3 * amount("CCC(=O)O")));
  }
  SYNTH("Cold dilute permanganate gives a vicinal diol but concentrated stock is excluded") {
    auto &v = mix({{"H2O", 100}, {"1-hexene", 1}, {"MnO4", 1}});
    advance();
    CHECK(amount("OCC(O)CCCC") > 0);
    v.mol["MnO4"] = .006;
    CHECK(rate("Mn-diol") == 0);
  }
  SYNTH("Hot oxidative cleavage accounts for a terminal carbon as carbon dioxide") {
    mix({{"H2O", 100}, {"1-hexene", 1}, {"MnO4", 5}}, 80);
    advance();
    CHECK(amount("CCCCC(=O)O") > 0);
    CHECK(n("CO2") == doctest::Approx(amount("CCCCC(=O)O")));
    CHECK(vessel().headspace[3] == doctest::Approx(n("CO2")));
    CHECK(amount("OCC(O)CCCC") == 0);
  }
  SYNTH("Cleaving a cyclic alkene produces only one dicarboxylic molecule") {
    mix({{"H2O", 100}, {"cyclohexene", 1}, {"MnO4", 5}}, 80);
    advance();
    CHECK(amount("OC(=O)CCCCC(=O)O") > 0);
    CHECK(amount("OC(=O)CCCCC(=O)O") + n("cyclohexene") == doctest::Approx(.001));
  }
  V3_CASE("Moisture destroys Grignard reagent on contact even before the first time step") {
    ml("THF", 5);
    ml("EtMgBr", .15);
    CHECK(n("EtMgBr") > 0);
    const double amount = n("EtMgBr");
    ml("H2O", 3);
    CHECK(n("EtMgBr") == doctest::Approx(0));
    CHECK(amountOf(vessel(), "CC") == doctest::Approx(amount));
    CHECK(vessel().temp > 25);
    ChemVesselVisualSnapshot visual{};
    REQUIRE(chemsim_vessel_get_visual_snapshot(s, 1, &visual));
    CHECK((visual.hazard_flags & CHEM_FLAMMABLE) != 0);
  }
  SYNTH("Anhydrous protic solvents also quench aryl Grignard reagents") {
    mix({{"EtOH", 30}, {"PhMgBr", 1}});
    advance(0);
    CHECK(n("PhMgBr") == 0);
    CHECK(amount("c1ccccc1") == doctest::Approx(.001));
    CHECK(amount("CCO[Mg]Br") == doctest::Approx(.001));
  }
  SYNTH("Hydride moisture failure evolves four equivalents of collectable hydrogen") {
    auto &v = mix({{"H2O", 10}, {"LiAlH4", 1}});
    advance(0);
    CHECK(n("H2") == doctest::Approx(.004));
    CHECK(n("H2O") == doctest::Approx(.006));
    CHECK(v.headspace[0] == doctest::Approx(.004));
    CHECK((v.hazard & CHEM_FLAMMABLE) != 0);
    CHECK(v.temp > 25);
  }
  SYNTH("Protic hydride quench is limited by donor equivalents") {
    mix({{"EtOH", 2}, {"LiAlH4", 1}});
    advance(0);
    CHECK(n("H2") == doctest::Approx(.002));
    CHECK(n("LiAlH4") == doctest::Approx(.0005));
    CHECK(amount("CC[O-]") == doctest::Approx(.002));
  }
}

TEST_SUITE("v3-organic") {
  SYNTH("Boc blocks an amine and TFA restores it without competing reprotection") {
    auto &v = mix({{"DMSO", 30}, {"ethylamine", 1}, {"Boc2O", 2}});
    advance(10);
    const double protectedAmount = amount("CCNC(=O)OC(C)(C)C");
    CHECK(protectedAmount > 0);
    CHECK(protectedAmount == doctest::Approx(n("tert-butanol")));
    CHECK(protectedAmount == doctest::Approx(n("CO2")));
    v.mol["TFA"] = .001;
    CHECK(rate("Boc") == 0);
    const double free = n("ethylamine");
    advance(10);
    CHECK(n("ethylamine") > free);
    CHECK(n("ethylamine") + amount("CCNC(=O)OC(C)(C)C") == doctest::Approx(.001));
    CHECK(amount("C=C(C)C") == doctest::Approx(n("ethylamine") - free));
  }
  SYNTH("TBS ether protection and fluoride cleavage regenerate the alcohol") {
    auto &v = mix({{"DMSO", 40}, {"propanol", 1}, {"TBSCl", 1}});
    advance(10);
    const double protectedAmount = amount("CCCO[Si](C)(C)C(C)(C)C");
    CHECK(protectedAmount > 0);
    const double free = n("propanol");
    v.mol["TBAF"] = .002;
    advance(10);
    CHECK(n("propanol") > free);
    CHECK(n("TBAOH") == doctest::Approx(n("propanol") - free));
    CHECK(amount("F[Si](C)(C)C(C)(C)C") == doctest::Approx(n("TBAOH")));
  }
  SYNTH("DCC couples arbitrary acid and amine with stoichiometric DCU precipitate") {
    mix({{"THF", 100}, {"benzoic-acid", 1}, {"ethylamine", 1}, {"DCC", 1}});
    advance();
    CHECK(amount("CCNC(=O)c1ccccc1") > 0);
    CHECK(n("DCU") == doctest::Approx(amount("CCNC(=O)c1ccccc1")));
    CHECK(n("DCC") + n("DCU") == doctest::Approx(.001));
    ChemVesselVisualSnapshot visual{};
    REQUIRE(chemsim_vessel_get_visual_snapshot(s, 1, &visual));
    CHECK(visual.precipitate_height_m > 0);
    CHECK(visual.solid_volume_litres > 0);
  }
  SYNTH("An absent DCC or a protected amine prevents amide coupling") {
    auto &v = mix({{"THF", 100}, {"benzoic-acid", 1}, {"ethylamine", 1}});
    CHECK(rate("DCC") == 0);
    v.mol["ethylamine"] = 0;
    v.mol["DCC"] = .001;
    addAmount(v, identify(v, parseSmiles("CCNC(=O)OC(C)(C)C")), .001);
    CHECK(rate("DCC") == 0);
  }
  SYNTH("Fischer esterification requires acid and heat and works beyond ethyl acetate") {
    auto &v = mix({{"benzoic-acid", 1}, {"propanol", 4}});
    CHECK(rate("Fischer") == 0);
    v.mol["H"] = .001;
    CHECK(rate("Fischer") == 0);
    v.temp = 75;
    advance();
    CHECK(amount("CCCOC(=O)c1ccccc1") > 0);
    CHECK(amount("CCCOC(=O)c1ccccc1") == doctest::Approx(n("H2O")));
    CHECK(n("H") == .001);
  }
  SYNTH("Saponification returns alcohol and the legacy analytical acetate pool") {
    mix({{"H2O", 10}, {"ester", 1}, {"OH", 1}});
    advance();
    CHECK(n("EtOH") > 0);
    CHECK(n("Ac") == doctest::Approx(n("boundAc")));
    CHECK(n("Ac") == doctest::Approx(n("EtOH")));
    CHECK(n("ester") + n("EtOH") == doctest::Approx(.001));
  }
  SYNTH("Saponification reuses products of an earlier noncatalog esterification") {
    auto &v = mix({{"benzoic-acid", 1}, {"propanol", 4}, {"H", .01}}, 65);
    advance(10);
    auto ester = amount("CCCOC(=O)c1ccccc1");
    REQUIRE(ester > 0);
    v.mol["H"] = 0;
    v.mol["OH"] = .001;
    advance(1);
    CHECK(amount("CCCOC(=O)c1ccccc1") < ester);
    CHECK(amount("[O-]C(=O)c1ccccc1") == doctest::Approx(ester - amount("CCCOC(=O)c1ccccc1")));
  }
  SYNTH("The measured hydrolysis rate ratio follows the 4-tert-butyl chair populations") {
    mix({{"cis-4-tert-butylcyclohexyl-acetate", 1}, {"OH", 1}});
    double k1 = rate("saponify");
    advance(.0001);
    double x1 = n("Ac");
    mix({{"trans-4-tert-butylcyclohexyl-acetate", 1}, {"OH", 1}});
    double k2 = rate("saponify");
    advance(.0001);
    CHECK(k2 / k1 > 5.);
    CHECK(n("Ac") / x1 == doctest::Approx(k2 / k1).epsilon(.0001));
  }
  V3_CASE("Synthesized molecules persist through cloning, liquid transfer and composition JSON") {
    ml("DMSO", 5);
    ml("2-bromobutane", .5);
    g("NaOEt", .1);
    tick(.5);
    const double amount = amountOf(vessel(), "CC=CC");
    REQUIRE(amount > 0);
    Sim clone(chemsim_clone(s), chemsim_destroy);
    REQUIRE(clone);
    reset(2);
    double ml_to_move = vessel().aqueous * 500;
    REQUIRE(chemsim_pipette_transfer_ml(s, 1, s, 2, ml_to_move) == 0);
    CHECK(amountOf(vessel(2), "CC=CC") == doctest::Approx(amount * .5));
    CHECK(amountOf(vessel(1), "CC=CC") == doctest::Approx(amount * .5));
    CHECK(amountOf(clone->vessels.at(1), "CC=CC") == doctest::Approx(amount));
    char buf[8192]{};
    REQUIRE(chemsim_vessel_get_composition_json_utf8(s, 2, buf, sizeof buf) == 0);
    CHECK(string(buf).find("smiles:CC=CC") != string::npos);
  }
  V3_CASE("Dry organic solvent accepts a solid organic agent before any water arrives") {
    ml("DCM", 5);
    g("PCC", .15);
    CHECK(n("PCC") > 0);
    ml("propanol", .5);
    tick(.2);
    CHECK(amountOf(vessel(), "CCC=O") > 0);
    CHECK(n("H2O") == 0);
  }
}
namespace {
double peakAt(string_view text, string_view group) {
  for (const auto &p : infraredPeaks(perceive(text)))
    if (p.assignment == group)
      return p.wavenumber;
  return 0;
}
} // namespace
TEST_SUITE("v3-organic") {
  TEST_CASE("Synthetic IR has separate O-H, C=O and aldehydic doublet assignments") {
    CHECK(peakAt("OCC", "O-H") == 3350);
    CHECK(peakAt("CC=O", "aldehyde C=O") == 1730);
    auto peaks = infraredPeaks(perceive("CC=O"));
    CHECK(count_if(peaks.begin(), peaks.end(), [](const IRPeak &p) { return p.assignment == "-CHO"; }) == 2);
    CHECK(peakAt("CC(=O)C", "-CHO") == 0);
    CHECK(peakAt("CC(=O)O", "acid O-H") == 2950);
  }
  TEST_CASE("Carbonyl conjugation and four and five member ring strain are additive shifts") {
    const double co = peakAt("CC(=O)C", "ketone C=O");
    CHECK(peakAt("C=CC(=O)C", "ketone C=O") == co - 25);
    CHECK(peakAt("O=C1CCC1", "ketone C=O") == co + 65);
    CHECK(peakAt("O=C1CCCC1", "ketone C=O") == co + 30);
    CHECK(peakAt("O=C1C=CCC1", "ketone C=O") == co + 30 - 25);
  }
  TEST_CASE("Pseudo-Voigt band is symmetric at the half-height points in absorbance") {
    vector<IRPeak> peaks{{2000, 60, 1, "band"}};
    vector<double> values(3601);
    infraredSpectrum(peaks, values);
    CHECK(values[2000] == doctest::Approx(10));
    CHECK(values[1970] == doctest::Approx(values[2030]));
    CHECK(values[2030] == doctest::Approx(100 * pow(10., -.5)));
    CHECK(values[0] > 99);
    CHECK(values.back() > 99);
  }
  SYNTH("Mixture IR superposes mole-weighted absorbances, not percent transmission") {
    vector<double> a(361), b(361), ab(361);
    infraredSpectrum(mixturePeaks(mix({{"acetone", 1}})), a);
    infraredSpectrum(mixturePeaks(mix({{"EtOH", 1}})), b);
    infraredSpectrum(mixturePeaks(mix({{"acetone", 1}, {"EtOH", 3}})), ab);
    for (size_t i = 0; i < ab.size(); ++i)
      CHECK(ab[i] == doctest::Approx(pow(a[i], .25) * pow(b[i], .75)));
  }
  TEST_CASE("IR bounds and empty spectra are defined") {
    vector<double> bins(1);
    CHECK_THROWS(infraredSpectrum({}, bins));
    bins.resize(42);
    infraredSpectrum({}, bins);
    CHECK(all_of(bins.begin(), bins.end(), [](double y) { return y == 100; }));
  }
  TEST_CASE("Snyder silica retention decreases as the ethyl acetate fraction increases") {
    auto phenol = perceive("Oc1ccccc1");
    const auto weak = predictTLC(phenol, 0), mixed = predictTLC(phenol, .25), strong = predictTLC(phenol, 1);
    CHECK(weak.rf > 0);
    CHECK(weak.rf < mixed.rf);
    CHECK(mixed.rf < strong.rf);
    CHECK(strong.rf < 1);
    CHECK(predictTLC(perceive("c1ccc2ccccc2c1"), .25).rf > mixed.rf);
    CHECK_THROWS(predictTLC(phenol, 1.01));
    CHECK_THROWS(predictTLC(phenol, .5, 3));
  }
  TEST_CASE("TLC UV 254, iodine and permanganate stains respond to distinct sites") {
    auto arene = predictTLC(perceive("c1ccccc1"), .3);
    auto alkene = predictTLC(perceive("C=CCC"), .3);
    auto alcohol = predictTLC(perceive("CCCO"), .3);
    CHECK(arene.uv_active);
    CHECK(arene.iodine);
    CHECK_FALSE(arene.kmno4);
    CHECK_FALSE(alkene.uv_active);
    CHECK(alkene.iodine);
    CHECK(alkene.kmno4);
    CHECK_FALSE(alcohol.uv_active);
    CHECK(alcohol.kmno4);
  }
  TEST_CASE("Matching acidic or basic modifiers suppress TLC tailing") {
    auto acid = perceive("O=C(O)c1ccccc1"), amine = perceive("Nc1ccccc1");
    CHECK(predictTLC(acid, .2).tailing);
    CHECK_FALSE(predictTLC(acid, .2, acidic).tailing);
    CHECK(predictTLC(acid, .2, basic).tailing);
    CHECK(predictTLC(amine, .2).tailing);
    CHECK_FALSE(predictTLC(amine, .2, basic).tailing);
  }
  SYNTH("TLC orders spots, normalizes amounts and includes synthesized products") {
    auto &v = mix({{"benzoic-acid", 1}, {"naphthalene", 1}});
    addAmount(v, identify(v, parseSmiles("CCC=O")), .002);
    auto spots = runTLC(v, .25);
    REQUIRE(spots.size() == 3);
    CHECK(spots.front().id == "benzoic-acid");
    CHECK(spots.back().id == "naphthalene");
    CHECK(spots[1].fraction == doctest::Approx(.5));
    v.blind = true;
    CHECK_THROWS(runTLC(v, .2));
    CHECK_THROWS(mixturePeaks(v));
  }
}

TEST_SUITE("v3-organic") {
  V3_CASE("Henderson-Hasselbalch gives opposite logD slopes for acids and bases") {
    const auto &reg = vessel().mol.registry();
    auto d = [&](const char *name, double ph) {
      const auto &sp = reg[reg.require(name)];
      return chem::logDistribution(*sp.molecule, ph, &sp);
    };
    CHECK(d("benzoic-acid", 1) > d("benzoic-acid", 8) + 3);
    CHECK(d("phenol", 7) > d("phenol", 13) + 2);
    CHECK(d("aniline", 1) < d("aniline", 8) - 3);
    CHECK(d("naphthalene", 1) == d("naphthalene", 14));
    CHECK(chem::organicFraction(0, .01, .01) == doctest::Approx(.5));
    CHECK(chem::organicFraction(1, .001, .01) == doctest::Approx(.5));
  }
  V3_CASE("Four-solute extraction at low pH transfers the protonated amine to water") {
    reset(2);
    reset(3);
    ml("HCl-1M", 10);
    ml("hexane", 10);
    const vector<const char *> names = {"benzoic-acid", "phenol", "aniline", "naphthalene"};
    for (const auto *key : names)
      g(key, .005);
    map<string, double> before;
    for (const auto *key : names)
      before[key] = n(key);
    CHECK(ph() < 2);
    CHECK_FALSE(chem::extractLLE(vessel(), vessel(2), vessel(3)));
    for (const auto *key : names) {
      CAPTURE(key);
      CHECK(n(key) == 0);
      CHECK(vessel(2).get(key) + vessel(3).get(key) == doctest::Approx(before[key]));
      const double org = vessel(2).get(key) / before[key];
      if (string_view(key) == "aniline")
        CHECK(org < .05);
      else
        CHECK(org > .9);
    }
    CHECK(chem::liquidVolume(vessel()) == doctest::Approx(0));
    CHECK(chem::liquidVolume(vessel(2)) == doctest::Approx(.01));
    CHECK(vessel(3).aqueous == doctest::Approx(.01));
  }
  V3_CASE("Basic extraction removes acid and phenol while preserving neutral arene and amine") {
    reset(2);
    reset(3);
    ml("NaOH-1M", 10);
    ml("DCM", 10);
    for (const auto *id : {"benzoic-acid", "phenol", "aniline", "naphthalene"})
      g(id, .005);
    CHECK(ph() > 12);
    CHECK(chem::extractLLE(vessel(), vessel(2), vessel(3)));
    CHECK(vessel(3).get("benzoic-acid") > 100 * vessel(2).get("benzoic-acid"));
    CHECK(vessel(3).get("phenol") > 20 * vessel(2).get("phenol"));
    CHECK(vessel(2).get("aniline") > 10 * vessel(3).get("aniline"));
    CHECK(vessel(2).get("naphthalene") > 100 * vessel(3).get("naphthalene"));
  }
  V3_CASE("The layer order follows density in ether, ester, hexane, DCM and chloroform") {
    for (const char *solvent : {"diethyl-ether", "ethyl-acetate", "hexane", "DCM", "chloroform"}) {
      CAPTURE(solvent);
      reset();
      reset(2);
      reset(3);
      ml("H2O", 10);
      ml(solvent, 10);
      const bool dense = string_view(solvent) == "DCM" || string_view(solvent) == "chloroform";
      CHECK(chem::extractLLE(vessel(), vessel(2), vessel(3)) == dense);
      CHECK(vessel(2).get("H2O") == 0);
      CHECK(vessel(3).get("H2O") > 0);
    }
  }
  V3_CASE("A mixed organic layer follows mass per volume and carries unknown synthesized material") {
    reset(2);
    reset(3);
    ml("H2O", 10);
    ml("hexane", 2);
    ml("DCM", 8);
    addAmount(vessel(), identify(vessel(), parseSmiles("C=CCCCC=C")), .00001);
    vessel().blind = true;
    CHECK(chem::extractLLE(vessel(), vessel(2), vessel(3)));
    CHECK(vessel(2).blind);
    CHECK(vessel(3).blind);
    CHECK(amountOf(vessel(2), "C=CCCCC=C") + amountOf(vessel(3), "C=CCCCC=C") == doctest::Approx(.00001));
    CHECK(vessel().products.empty());
  }
  V3_CASE("Extraction with one phase, duplicate receivers or insufficient room is atomic") {
    reset(2);
    reset(3);
    ml("H2O", 10);
    CHECK_THROWS(chem::extractLLE(vessel(), vessel(2), vessel(3)));
    ml("hexane", 10);
    auto before = vessel();
    CHECK_THROWS(chem::extractLLE(vessel(), vessel(2), vessel(2)));
    vessel(3).liquid_limit = .001;
    CHECK_THROWS(chem::extractLLE(vessel(), vessel(2), vessel(3)));
    CHECK(before.mol == vessel().mol);
    CHECK(vessel().aqueous == before.aqueous);
    CHECK(chem::liquidVolume(vessel(2)) == 0);
  }
  V3_CASE("A second smaller fresh-solvent extraction improves solute recovery") {
    reset(2);
    reset(3);
    ml("H2O", 10);
    ml("hexane", 5);
    g("phenol", .01);
    const double initial = n("phenol");
    chem::extractLLE(vessel(), vessel(2), vessel(3));
    const double first = vessel(2).get("phenol");
    REQUIRE(chemsim_vessel_dose_volume_ml(s, 3, "hexane", 5));
    chem::extractLLE(vessel(3), vessel(2), vessel(1));
    const double second = vessel(2).get("phenol");
    CHECK(second > first);
    CHECK(second + n("phenol") == doctest::Approx(initial));
  }
}
namespace {
double ethanolWt(const Vessel &v) {
  const double e = v.get("EtOH") * 46.07, w = v.get("H2O") * 18.015;
  return e / (e + w);
}
} // namespace
TEST_SUITE("v3-organic") {
  V3_CASE("Measured Antoine vapor pressures and pressure-dependent bubble points") {
    ml("ethanol", 10);
    CHECK(chem::bubblePoint(vessel()) == doctest::Approx(78.3).epsilon(.005));
    CHECK(chem::bubblePoint(vessel()) > perceive("CCO").bp_c + 10);
    vessel().pressure_atm = .5;
    CHECK(chem::bubblePoint(vessel()) < 68);
    vessel().pressure_atm = 2;
    CHECK(chem::bubblePoint(vessel()) > 90);
    reset();
    ml("H2O", 10);
    CHECK(chem::bubblePoint(vessel()) == doctest::Approx(100).epsilon(.001));
  }
  V3_CASE("Clausius-Clapeyron uses graph-estimated bp for a newly synthesized volatile") {
    auto &v = vessel();
    auto novel = identify(v, parseSmiles("CCCCCO"));
    REQUIRE(novel.id == no_species);
    addAmount(v, novel, .02);
    v.aqueous = .002;
    CHECK(chem::bubblePoint(v) == doctest::Approx(novel.molecule->bp_c));
    v.pressure_atm = .6;
    CHECK(chem::bubblePoint(v) < novel.molecule->bp_c);
  }
  V3_CASE("Heating below boiling consumes sensible heat before collecting any liquid") {
    reset(2);
    ml("H2O", 20);
    vessel().apparatus_mode = chem::distill_simple;
    const auto before = vessel();
    auto step = chem::distillStep(vessel(), vessel(2), 10, 1);
    CHECK(step.distilled_ml == 0);
    CHECK(vessel().temp == doctest::Approx(25 + 10 / before.capacity));
    CHECK(before.mol == vessel().mol);
  }
  V3_CASE("Reflux holds the bubble temperature, retaining every volatile mole") {
    reset(2);
    ml("ethanol", 10);
    ml("water", 5);
    auto before = vessel();
    vessel().apparatus_mode = chem::reflux;
    auto step = chem::distillStep(vessel(), vessel(2), 500, 100);
    CHECK(step.distilled_ml == 0);
    CHECK(vessel().temp == doctest::Approx(chem::bubblePoint(vessel())));
    CHECK(vessel().mol == before.mol);
    REQUIRE(chemsim_vessel_apply_heat_watts(s, 1, 500, 5));
    CHECK(vessel().mol == before.mol);
    CHECK(vessel().temp == doctest::Approx(chem::bubblePoint(vessel())));
  }
  V3_CASE("Fractional head is cooler and richer in the more volatile component than a simple still") {
    reset(2);
    ml("H2O", 15);
    ml("ethanol", 10);
    auto simple = vessel(), fractional = vessel(), a = vessel(2), b = vessel(2);
    simple.apparatus_mode = chem::distill_simple;
    fractional.apparatus_mode = chem::distill_frac;
    auto first = chem::distillStep(simple, a, 120, 65);
    auto second = chem::distillStep(fractional, b, 120, 65);
    REQUIRE(first.distilled_ml > 0);
    REQUIRE(second.distilled_ml > 0);
    CHECK(second.head_temp_c < first.head_temp_c);
    CHECK(ethanolWt(b) > ethanolWt(a));
    CHECK(ethanolWt(a) > ethanolWt(vessel()));
    CHECK(ethanolWt(simple) < ethanolWt(vessel()));
  }
  V3_CASE("Azeotrope clamping uses 95.6 mass percent, not 95.6 mole percent") {
    reset(2);
    ml("H2O", 3);
    ml("ethanol", 18);
    vessel().apparatus_mode = chem::distill_frac;
    auto step = chem::distillStep(vessel(), vessel(2), 100, 45);
    REQUIRE(step.distilled_ml > 0);
    CHECK(ethanolWt(vessel(2)) == doctest::Approx(.956).epsilon(1e-6));
    CHECK(vessel(2).get("EtOH") / (vessel(2).get("EtOH") + vessel(2).get("H2O")) < .90);
  }
  V3_CASE("Distillation of neat ethanol cannot create water") {
    reset(2);
    ml("ethanol", 20);
    vessel().apparatus_mode = chem::distill_frac;
    auto step = chem::distillStep(vessel(), vessel(2), 100, 43);
    REQUIRE(step.distilled_ml > 0);
    CHECK(ethanolWt(vessel(2)) == 1);
    CHECK(n("H2O") == 0);
  }
  V3_CASE("Rayleigh cuts conserve moles and liquid, cool the receiver and leave salt behind") {
    reset(2);
    ml("water", 20);
    ml("ethanol", 10);
    g("NaCl", .2);
    const auto before = vessel();
    vessel().apparatus_mode = chem::distill_simple;
    vessel().blind = true;
    double ml_total = 0;
    for (int i = 0; i < 5; ++i) {
      auto result = chem::distillStep(vessel(), vessel(2), 125, 18);
      ml_total += result.distilled_ml;
    }
    CHECK(ml_total > 0);
    CHECK(vessel(2).aqueous * 1000 == doctest::Approx(ml_total));
    CHECK(vessel().aqueous + vessel(2).aqueous == doctest::Approx(before.aqueous));
    for (auto key : {"EtOH", "H2O", "Na", "Cl"})
      CHECK(before.get(key) == doctest::Approx(n(key) + vessel(2).get(key)));
    CHECK(vessel(2).get("Na") == 0);
    CHECK(vessel(2).temp <= 25);
    CHECK(vessel(2).blind);
  }
  V3_CASE("Invalid modes, sealed pots and overflowing receivers roll back without heat or matter loss") {
    reset(2);
    ml("water", 10);
    auto before = vessel();
    CHECK_THROWS(chem::distillStep(vessel(), vessel(2), 1000, 10));
    vessel().apparatus_mode = chem::distill_simple;
    vessel().sealed = true;
    CHECK_THROWS(chem::distillStep(vessel(), vessel(2), 1000, 10));
    vessel().sealed = false;
    vessel(2).liquid_limit = .0001;
    CHECK_THROWS(chem::distillStep(vessel(), vessel(2), 1000, 10));
    CHECK(vessel().mol == before.mol);
    CHECK(vessel().temp == before.temp);
    CHECK(vessel(2).aqueous == 0);
  }
}

TEST_SUITE("v3-organic") {
  TEST_CASE("Moving a slash to the opposite alkene substituent preserves canonical identity") {
    CHECK(canonical("C/C(F)=C/Cl") == canonical("F\\C(C)=C/Cl"));
    CHECK(canonical("C/C(F)=C/Cl") != canonical("F/C(C)=C/Cl"));
    CHECK(canonical("C/C=C/C=C\\C") == canonical("C\\C=C\\C=C/C"));
  }
  V3_CASE("The memory catalog embeds the complete organic graph and pathway tables") {
    ifstream in("data/reagents.json");
    string raw(istreambuf_iterator<char>(in), {});
    Sim memory(chemsim_create_from_memory(raw.c_str(), "[]"), chemsim_destroy);
    REQUIRE(memory);
    CHECK(memory->registry->organic_ids == s->registry->organic_ids);
    CHECK(memory->registry->reactions.size() == s->registry->reactions.size());
    for (auto *instance : {s, memory.get()}) {
      REQUIRE(chemsim_vessel_reset(instance, 1, 25));
      REQUIRE(chemsim_vessel_dose_volume_ml(instance, 1, "DMF", 10));
      REQUIRE(chemsim_vessel_dose_volume_ml(instance, 1, "2-bromobutane", 1));
      REQUIRE(chemsim_vessel_add_reagent(instance, 1, "tBuOK", .05));
      REQUIRE(chemsim_vessel_tick(instance, 1, .5, 25, 0));
    }
    const auto &other = memory->vessels.at(1);
    REQUIRE_FALSE(other.products.empty());
    CHECK(other.mol == vessel().mol);
    CHECK(other.products.size() == vessel().products.size());
    for (const auto &[canonicalName, product] : other.products)
      CHECK(product.moles == vessel().products.at(canonicalName).moles);
  }
  V3_CASE("Active competing organic rewrites fit the same vessel time budget") {
    ml("DMSO", 10);
    ml("2-bromobutane", .5);
    g("NaOEt", .4);
    constexpr int samples = 2048;
    const auto start = chrono::steady_clock::now();
    int ok = 1;
    for (int i = 0; i < samples; ++i)
      ok &= chemsim_vessel_tick(s, 1, .001, 25, 0);
    const double ms = chrono::duration<double, milli>(chrono::steady_clock::now() - start).count() / samples;
    printf("ChemSimCore competing organic tick: %.6f ms/vessel (%d Release ticks)\n", ms, samples);
    CHECK(ok == 1);
    CHECK(ms < .2);
    CHECK(amountOf(vessel(), "C=CCC") > 0);
    CHECK(amountOf(vessel(), "CC=CC") > 0);
    CHECK(n("NaOEt") > 0);
    CHECK(n("2-bromobutane") > 0);
  }
}
