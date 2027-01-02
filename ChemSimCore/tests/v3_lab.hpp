#pragma once
#include "state.hpp"
#include <doctest.h>
#include <cmath>
#include <memory>

struct V3Lab {
  using Sim = std::unique_ptr<ChemLabSim, decltype(&chemsim_destroy)>;
  Sim sim{chemsim_create("data"), chemsim_destroy};
  ChemLabSim *s = sim.get();
  V3Lab() { reset(); }
  void reset(int id = 1) { REQUIRE(chemsim_vessel_reset(s, id, 25)); }
  Vessel &vessel(int id = 1) { return s->vessels.at(id); }
  double n(const char *id) { return vessel().get(id); }
  void ml(const char *id, double x) { REQUIRE(chemsim_vessel_dose_volume_ml(s, 1, id, x)); }
  void g(const char *id, double x) { REQUIRE(chemsim_vessel_add_reagent(s, 1, id, x)); }
  void tick(double dt = 1. / 60) { REQUIRE(chemsim_vessel_tick(s, 1, dt, 25, 0)); }
  double ph() {
    ChemVesselVisualSnapshot v{};
    REQUIRE(chemsim_vessel_get_visual_snapshot(s, 1, &v));
    return v.ph;
  }
};
#define V3_CASE(name) TEST_CASE_FIXTURE(V3Lab, name)
