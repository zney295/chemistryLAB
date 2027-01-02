#pragma once
#include "chemsim_c_api.h"
#include <initializer_list>

// Static-link host adapter only. Some hosts own one clone per physical vessel,
// with the sample in slot 0 and independent gas traps in the other slots.
// Keep those ownership boundaries out of the portable simulation ABI.
namespace chemsim {
class VesselBatch {
  ChemLabSim *owners[3]{};
  ChemLabSim *work = nullptr;
  int count = 0;

public:
  // Borrow two or three distinct clones of the same catalog synchronously.
  // Work slots are numbered in argument order. Dropping a batch rolls back.
  explicit VesselBatch(std::initializer_list<ChemLabSim *> simulations) noexcept;
  ~VesselBatch();
  VesselBatch(const VesselBatch &) = delete;
  VesselBatch &operator=(const VesselBatch &) = delete;
  ChemLabSim *get() const noexcept { return work; }
  bool commit() noexcept;
};
} // namespace chemsim
