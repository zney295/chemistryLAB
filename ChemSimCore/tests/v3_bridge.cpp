#include "v3_lab.hpp"
#include "chemsim/vessel_batch.hpp"
#include "organic/organic_rewriter.hpp"
#include "solvers/acid_base.hpp"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <json.hpp>

namespace {
using namespace std;
using Json = nlohmann::json;
using chemsim::VesselBatch;

struct Bridge : V3Lab {
  Sim a{chemsim_clone(s), chemsim_destroy};
  Sim b{chemsim_clone(s), chemsim_destroy};
  Sim c{chemsim_clone(s), chemsim_destroy};
  Bridge() {
    for (auto *owner : {a.get(), b.get(), c.get()})
      REQUIRE(chemsim_vessel_reset(owner, 0, 25));
  }
  const Vessel &sample(const Sim &owner) const { return owner->vessels.at(0); }
  void feed() {
    REQUIRE(chemsim_vessel_dose_volume_ml(a.get(), 0, "DCM", 10));
    REQUIRE(chemsim_vessel_dose_volume_ml(a.get(), 0, "water", 15));
    REQUIRE(chemsim_vessel_add_reagent(a.get(), 0, "phenol", .01));
  }
};
#define BRIDGE(name) TEST_CASE_FIXTURE(Bridge, name)

TEST_SUITE("v3-bridge") {
  BRIDGE("The native adapter rejects duplicate, unrelated, missing and null samples") {
    Sim unrelated(chemsim_create("data"), chemsim_destroy);
    REQUIRE(chemsim_vessel_reset(unrelated.get(), 0, 25));
    CHECK_FALSE((VesselBatch{a.get(), a.get()}.get()));
    CHECK_FALSE((VesselBatch{a.get(), unrelated.get()}.get()));
    CHECK_FALSE((VesselBatch{a.get(), s}.get()));
    CHECK_FALSE((VesselBatch{a.get(), nullptr}.get()));
    CHECK_FALSE((VesselBatch{a.get()}.get()));
  }
  BRIDGE("An abandoned grouped extraction commits none of the staged vessels") {
    feed();
    int32_t bottom = 0;
    {
      VesselBatch batch{a.get(), b.get(), c.get()};
      REQUIRE(chemsim_vessel_extract_lle(batch.get(), 0, 1, 2, &bottom) == 0);
      CHECK(bottom == 1);
    }
    CHECK(sample(a).get("DCM") > 0);
    CHECK(sample(a).get("H2O") > 0);
    CHECK(sample(b).get("DCM") == 0);
    CHECK(sample(c).get("H2O") == 0);
  }
  BRIDGE("Linked sample commits preserve practice clones, gas traps and blind provenance") {
    feed();
    a->vessels.at(0).blind = true;
    for (auto *owner : {a.get(), b.get(), c.get()}) {
      REQUIRE(chemsim_vessel_reset(owner, 2, 25));
      owner->vessels.at(2).trap.moles[3] = .00023;
    }
    Sim saved(chemsim_clone(a.get()), chemsim_destroy);
    VesselBatch batch{a.get(), b.get(), c.get()};
    int32_t bottom = 0;
    REQUIRE(chemsim_vessel_extract_lle(batch.get(), 0, 1, 2, &bottom) == 0);
    REQUIRE(batch.commit());
    CHECK_FALSE(batch.commit());
    for (auto *owner : {a.get(), b.get(), c.get()})
      CHECK(owner->vessels.at(2).trap.moles[3] == .00023);
    CHECK(sample(b).get("DCM") == sample(saved).get("DCM"));
    CHECK(sample(c).get("H2O") == sample(saved).get("H2O"));
    CHECK(sample(a).get("H2O") == 0);
    CHECK(sample(b).blind);
    CHECK(sample(c).blind);
  }
  BRIDGE("A distillation step moves condensate between two slot-zero simulator handles") {
    REQUIRE(chemsim_vessel_dose_volume_ml(a.get(), 0, "ethanol", 20));
    REQUIRE(chemsim_vessel_set_conditions(a.get(), 0, CHEM_APPARATUS_DISTILL_FRAC, CHEM_ATMOSPHERE_AIR, 1,
                                          0) == 0);
    auto original = sample(a).get("EtOH");
    double head = 0, ml = 0;
    VesselBatch batch{a.get(), b.get()};
    REQUIRE(chemsim_vessel_distill_step(batch.get(), 0, 1, 100, 40, &head, &ml) == 0);
    CHECK(sample(b).get("EtOH") == 0);
    REQUIRE(batch.commit());
    CHECK(sample(b).get("EtOH") > 0);
    CHECK(sample(a).get("EtOH") + sample(b).get("EtOH") == doctest::Approx(original));
    CHECK(head > 70);
    CHECK(ml == doctest::Approx(sample(b).aqueous * 1000));
  }
  BRIDGE("C99 UV condition switches graph products and remains local to a clone") {
    REQUIRE(chemsim_vessel_dose_volume_ml(a.get(), 0, "1-hexene", 2));
    REQUIRE(chemsim_vessel_dose_volume_ml(a.get(), 0, "HBr", 1));
    Sim saved(chemsim_clone(a.get()), chemsim_destroy);
    REQUIRE(chemsim_vessel_set_conditions(a.get(), 0, 0, 1, 1, 1) == 0);
    for (auto *instance : {a.get(), saved.get()})
      REQUIRE(chemsim_vessel_tick(instance, 0, .1, 25, 0));
    CHECK(chem::organic::amountOf(sample(a), "CCCCCCBr") > 0);
    CHECK(chem::organic::amountOf(sample(a), "CC(Br)CCCC") == 0);
    CHECK(chem::organic::amountOf(sample(saved), "CC(Br)CCCC") > 0);
    CHECK_FALSE(sample(saved).uv_light);
  }
  BRIDGE("Standalone perception returns structured JSON and respects the exact UTF-8 byte count") {
    char buffer[4096];
    constexpr char smiles[] = "O=C1C=CCC1";
    REQUIRE(chemsim_organic_perceive_smiles_json_utf8(smiles, buffer, sizeof buffer) == 0);
    auto report = Json::parse(buffer);
    CHECK(report["formula"] == "C5H6O");
    CHECK(report["rings"][0]["size"] == 5);
    REQUIRE(report["ir_peaks"].is_array());
    bool found = false;
    for (const auto &peak : report["ir_peaks"])
      if (peak["assignment"] == "ketone C=O") {
        found = true;
        CHECK(peak["cm_1"] == 1720);
      }
    CHECK(found);
    auto bytes = string(buffer).size();
    CHECK(chemsim_organic_perceive_smiles_json_utf8(smiles, buffer, bytes) == 1);
    CHECK(buffer[0] == '\0');
    CHECK(chemsim_organic_perceive_smiles_json_utf8(smiles, buffer, bytes + 1) == 0);
    CHECK(Json::parse(buffer) == report);
  }
  BRIDGE("Memory mode returns identical IR, TLC, canonical product and UTF-8 equation data") {
    auto read = [](const char *file) {
      ifstream f(file);
      return string(istreambuf_iterator<char>(f), {});
    };
    Sim memory(
        chemsim_create_from_memory(read("data/reagents.json").c_str(), read("data/contracts.json").c_str()),
        chemsim_destroy);
    REQUIRE(memory);
    array<array<float, 361>, 2> spectra{};
    array<string, 2> peaks, tlc, composition;
    int i = 0;
    for (auto *instance : {a.get(), memory.get()}) {
      char buffer[32768]{};
      REQUIRE(chemsim_vessel_reset(instance, 0, 25));
      REQUIRE(chemsim_vessel_dose_volume_ml(instance, 0, "DMSO", 10));
      REQUIRE(chemsim_vessel_dose_volume_ml(instance, 0, "ethylamine", 1));
      REQUIRE(chemsim_vessel_add_reagent(instance, 0, "benzoic-acid", .05));
      REQUIRE(chemsim_vessel_add_reagent(instance, 0, "DCC", .05));
      REQUIRE(chemsim_vessel_tick(instance, 0, 1., 25, 0));
      REQUIRE(chemsim_vessel_get_ir_spectrum(instance, 0, 361, spectra[i].data(), buffer, sizeof buffer) ==
              0);
      peaks[i] = buffer;
      REQUIRE(chemsim_vessel_run_tlc(instance, 0, .5, CHEM_TLC_BASIC, buffer, sizeof buffer) == 0);
      tlc[i] = buffer;
      REQUIRE(chemsim_vessel_get_composition_json_utf8(instance, 0, buffer, sizeof buffer) == 0);
      composition[i++] = buffer;
    }
    CHECK(peaks[0] == peaks[1]);
    CHECK(tlc[0] == tlc[1]);
    CHECK(composition[0] == composition[1]);
    CHECK(composition[0].find("R′") != string::npos);
    CHECK(composition[0].find('?') == string::npos);
    CHECK(spectra[0] == spectra[1]);
  }
  V3_CASE("All contact sequences balance the signed proton and element ledgers") {
    size_t sum = 0;
    for (size_t stage = 0; stage < size_t(chem::Stage::organic); ++stage) {
      const auto rows = s->registry->pathways(chem::Stage(stage));
      int sequence = -1;
      for (const auto &p : rows) {
        CAPTURE(p.id);
        CHECK(p.sequence >= sequence);
        sequence = p.sequence;
        FormulaBalance delta;
        for (const auto &[id, k] : p.terms)
          delta.add(s->registry->species[id], k);
        CHECK(delta.balanced(1e-10));
        ++sum;
      }
    }
    CHECK(sum >= 36);
    CHECK(sum + s->registry->pathways(chem::Stage::organic).size() == s->registry->reactions.size());
  }
  V3_CASE("The bicarbonate assay never spends a polyprotic pool twice") {
    auto &v = vessel();
    v.aqueous = .1;
    v.mol["C"] = v.mol["bicarb"] = .01;
    v.mol["citric"] = .002;
    v.mol["citEq"] = .001;
    v.mol["oxalic"] = .001;
    CHECK(chem::runSpecials(v, chem::Stage::assay, 0) == doctest::Approx(.007));
    CHECK(v.get("CO2") == doctest::Approx(.007));
    CHECK(v.headspace[3] == doctest::Approx(v.get("CO2")));
    CHECK(v.get("citEq") == doctest::Approx(.006));
    CHECK(v.get("oxEq") == doctest::Approx(.002));
    CHECK(v.get("bicarb") == doctest::Approx(.003));
    CHECK(chem::runSpecials(v, chem::Stage::assay, 1) == 0);
  }
  V3_CASE("Bound ammonia, available acid and heat are identical with embedded pathways") {
    ifstream in("data/reagents.json");
    const string reagents(istreambuf_iterator<char>(in), {});
    Sim memory(chemsim_create_from_memory(reagents.c_str(), "[]"), chemsim_destroy);
    REQUIRE(memory);
    for (auto *simulator : {s, memory.get()}) {
      REQUIRE(chemsim_vessel_reset(simulator, 1, 25));
      auto &v = simulator->vessels.at(1);
      v.aqueous = .01;
      v.mol["N"] = .003;
      v.mol["boundN"] = .001;
      v.mol["H"] = .004;
      v.mol["boundAc"] = .001;
      REQUIRE(chem::runSpecials(v, chem::Stage::buffering, 0) == doctest::Approx(.003));
      CHECK(v.get("boundN") == v.get("N"));
      CHECK(v.get("boundAc") == 0);
      CHECK(v.get("H") == doctest::Approx(.001));
      CHECK(v.temp == doctest::Approx(25 + (51500 * .002 + 2000 * .001) / v.capacity));
    }
    CHECK(vessel().mol == memory->vessels.at(1).mol);
    CHECK(vessel().discoveries == memory->vessels.at(1).discoveries);
  }
  V3_CASE("Dehydration requires both molarity thresholds and stops at the first hydration bound") {
    auto &v = vessel();
    v.aqueous = .001;
    v.mol["H"] = .025;
    v.mol["SO4"] = .011;
    v.mol["sucrose"] = .01;
    v.mol["H2O"] = .002;
    CHECK(chem::runSpecials(v, chem::Stage::dehydration, 0) == 0);
    v.mol["SO4"] = .012;
    CHECK(chem::runSpecials(v, chem::Stage::dehydration, 0) == doctest::Approx(.002));
    CHECK(v.get("charcoal") == doctest::Approx(.024));
    CHECK(v.get("H2O") == doctest::Approx(.024));
    CHECK(v.get("SO4") == .012);
    CHECK(chem::runSpecials(v, chem::Stage::dehydration, 0) == 0);
  }
  TEST_CASE("Directory overrides control adsorption and reject invalid budgets or stoichiometry") {
    namespace fs = std::filesystem;
    struct Directory {
      fs::path path;
      explicit Directory(fs::path p) : path(std::move(p)) {
        if (!fs::create_directory(path))
          throw runtime_error("test fixture already exists");
      }
      ~Directory() {
        error_code ec;
        for (auto name : {"reagents.json", "contracts.json", "reactions_unified.json"})
          fs::remove(path / name, ec);
        fs::remove(path, ec);
      }
    } directory(fs::temp_directory_path() /
                ("chemsim-pathways-" + to_string(chrono::steady_clock::now().time_since_epoch().count())));
    for (auto name : {"reagents.json", "contracts.json"})
      fs::copy_file(fs::path("data") / name, directory.path / name);
    auto load = [&](const char *row) {
      ofstream(directory.path / "reactions_unified.json") << "[" << row << "]";
      const auto path = directory.path.u8string();
      return V3Lab::Sim(chemsim_create(reinterpret_cast<const char *>(path.c_str())), chemsim_destroy);
    };
    auto modified = load(R"({"id":"iodine_adsorption","bounds":[{"weights":{"charcoal":0.1,"adsI":-1}}]})");
    REQUIRE(modified);
    REQUIRE(chemsim_vessel_reset(modified.get(), 0, 25));
    auto &v = modified->vessels.at(0);
    v.mol["I2"] = .004;
    v.mol["charcoal"] = .01;
    v.aqueous = .02;
    REQUIRE(chem::runSpecials(v, chem::Stage::dissolution, 0) == doctest::Approx(.001));
    CHECK(v.get("adsI") == doctest::Approx(.001));
    CHECK(v.get("I2") == doctest::Approx(.003));
    CHECK(chem::runSpecials(v, chem::Stage::dissolution, 0) == 0);
    CHECK_FALSE(load(R"({"id":"iodine_adsorption","bounds":[{"divisor":0,"weights":{"I2":1}}]})"));
    CHECK_FALSE(load(R"({"id":"iodine_adsorption","bounds":[{"weights":{"unknown":1}}]})"));
    CHECK_FALSE(load(R"({"id":"iodine_adsorption","sequence":4})"));
    CHECK_FALSE(load(R"({"id":"iodine_adsorption","terms":{"I2":-1,"adsI":2}})"));
    CHECK_FALSE(load(R"({"id":"acetate_protonation","terms":{"boundAc":-1,"H":-2}})"));
  }
  V3_CASE("Every ordered feed pair gives the same analytical and product state with embedded registries") {
    auto read = [](const char *file) {
      ifstream input(file);
      return string(istreambuf_iterator<char>(input), {});
    };
    const auto reagents = read("data/reagents.json");
    const auto contracts = read("data/contracts.json");
    Sim memory(chemsim_create_from_memory(reagents.c_str(), contracts.c_str()), chemsim_destroy);
    REQUIRE(memory);
    REQUIRE(memory->registry->contracts.size() == 30);
    vector<string> supplies;
    for (const auto &row : Json::parse(reagents))
      supplies.emplace_back(row.at("id").get<string>());
    for (const auto &row : Json::parse(read("data/species.json")))
      if (row.contains("feed"))
        supplies.emplace_back(row.at("feed").get<string>());
    REQUIRE(supplies.size() >= 148);
    auto dose = [](ChemLabSim *simulator, const string &name) {
      return simulator->catalog.at(name).fraction
                 ? chemsim_vessel_dose_volume_ml(simulator, 1, name.c_str(), .2)
                 : chemsim_vessel_add_reagent(simulator, 1, name.c_str(), .02);
    };
    size_t checked = 0;
    double residual = 0;
    for (const auto &first : supplies)
      for (const auto &second : supplies) {
        CAPTURE(first);
        CAPTURE(second);
        ChemVesselVisualSnapshot view[2]{};
        int index = 0;
        for (auto *simulator : {s, memory.get()}) {
          if (!chemsim_vessel_reset(simulator, 1, 25) ||
              !chemsim_vessel_dose_volume_ml(simulator, 1, "water", 50) || !dose(simulator, first) ||
              !dose(simulator, second))
            FAIL("A catalog feed could not be dosed");
          for (int step = 0; step < 5; ++step)
            if (!chemsim_vessel_tick(simulator, 1, .02, 25, 0))
              FAIL("Could not advance step " << step);
          if (!chemsim_vessel_get_visual_snapshot(simulator, 1, &view[index]) || !isfinite(view[index].ph) ||
              !isfinite(view[index].temperature_c))
            FAIL("Nonfinite snapshot");
          ++index;
        }
        const auto &a = vessel();
        const auto &b = memory->vessels.at(1);
        if (!(a.mol == b.mol) || a.dry != b.dry || a.temp != b.temp || a.gas != b.gas ||
            a.headspace != b.headspace || a.products.size() != b.products.size() ||
            a.discoveries != b.discoveries || a.hazard != b.hazard || view[0].ph != view[1].ph)
          FAIL("Embedded and file-backed vessel states diverged");
        for (const auto &[name, product] : a.products)
          if (!b.products.contains(name) || b.products.at(name).moles != product.moles)
            FAIL("Product amount mismatch for " << name);
        const double charge = abs(chem::balance(a, chem::hydrogen(a)).charge);
        if (!(charge < 1e-10))
          FAIL("Charge residual " << charge);
        residual = max(residual, charge);
        ++checked;
      }
    CHECK(checked == supplies.size() * supplies.size());
    CHECK(residual < 1e-10);
    printf("ChemSimCore file/memory parity: %zu feed pairs, max charge residual %.6g M\n", checked, residual);
  }
}
} // namespace
