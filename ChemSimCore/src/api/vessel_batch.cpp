#include "chemsim/vessel_batch.hpp"
#include "state/vessel_state.hpp"

namespace chemsim {
VesselBatch::VesselBatch(std::initializer_list<ChemLabSim *> simulations) noexcept {
  if (simulations.size() < 2 || simulations.size() > 3)
    return;
  try {
    for (auto *sim : simulations) {
      if (!sim || (count && sim->registry != owners[0]->registry))
        return;
      for (int j = 0; j < count; ++j)
        if (owners[j] == sim)
          return;
      owners[count++] = sim;
    }
    auto batch = std::make_unique<ChemLabSim>(owners[0]->registry);
    for (int i = 0; i < count; ++i)
      batch->vessels.emplace(i, std::as_const(*owners[i]).vessels.at(0));
    work = batch.release();
  } catch (...) {
    // UE builds with exceptions disabled. Allocation and missing sample
    // errors are contained on the simulation side of the boundary.
  }
}
VesselBatch::~VesselBatch() {
  chemsim_destroy(work);
}
bool VesselBatch::commit() noexcept try {
  if (!work)
    return false;
  static_assert(std::is_nothrow_move_assignable_v<VesselStore>);
  VesselStore next[3];
  for (int i = 0; i < count; ++i) {
    next[i] = owners[i]->vessels;
    next[i].insert_or_assign(0, work->vessels.at(i));
  }
  for (int i = 0; i < count; ++i)
    owners[i]->vessels = std::move(next[i]);
  chemsim_destroy(work);
  work = nullptr;
  return true;
} catch (...) {
  return false;
}
} // namespace chemsim
