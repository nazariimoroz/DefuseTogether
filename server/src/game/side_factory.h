// Defuse Together — factory that materializes an ActiveSide by id.
//
// Keeps Session free of direct includes for every side header and gives
// progression code a single hook to swap implementations.

#pragma once

#include "active_side.h"

#include <memory>
#include <vector>

namespace defuse::game {

// Per-game side progression. The detective side (was 4 in the original
// design) was dropped; the quantum maze is now side 4.
inline const std::vector<int>& sideProgression() {
    static const std::vector<int> kOrder = {3, 1, 2, 4};
    return kOrder;
}

// Returns nullptr if `side_id` is not a known side.
std::shared_ptr<ActiveSide> createSide(int side_id);

}  // namespace defuse::game
