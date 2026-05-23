// Defuse Together — Side 3 (Wires) active-side implementation.
//
// Wraps a WiresConfig and translates client `wire_cut` messages into
// Outcome events for the Session. Only player A may cut wires; B reads
// the rules.

#pragma once

#include "active_side.h"
#include "../generators/wires_gen.h"

#include <mutex>

namespace defuse::game {

class Side3Wires final : public ActiveSide {
public:
    explicit Side3Wires(side3::WiresConfig cfg);

    int sideId() const override { return 3; }
    nlohmann::json viewFor(Role role) const override;
    std::optional<Outcome> handleMessage(Role role,
                                         const std::string& type,
                                         const nlohmann::json& payload) override;

    // Test/debug hook — exposed so tests can verify generation.
    int correctIndex() const { return cfg_.correct_index; }
    bool completed() const { return completed_; }

private:
    static constexpr int kWrongCutPenaltySeconds = 30;

    mutable std::mutex mu_;
    side3::WiresConfig cfg_;
    bool completed_ = false;
};

}  // namespace defuse::game
