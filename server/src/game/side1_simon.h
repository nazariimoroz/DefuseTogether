// Defuse Together — Side 1 (Simon Says) active-side implementation.
//
// Canonical sequence lives server-side, growing by one random color each
// round. Players alternate rounds (A on odd, B on even). At each round
// boundary both clients get a fresh, independently shuffled mapping from
// local button id to canonical color.
//
// handleMessage(simon_press) translates the pressed local id through the
// caller's current mapping, compares to the expected canonical color,
// and advances or applies a timer penalty.

#pragma once

#include "active_side.h"
#include "../generators/simon_gen.h"

#include <array>
#include <mutex>
#include <random>
#include <vector>

namespace defuse::game {

class Side1Simon final : public ActiveSide {
public:
    // `target_rounds` controls how many successful rounds defuse the side.
    explicit Side1Simon(int target_rounds = 5);

    int sideId() const override { return 1; }
    nlohmann::json viewFor(Role role) const override;
    std::optional<Outcome> handleMessage(Role role,
                                         const std::string& type,
                                         const nlohmann::json& payload) override;

    // Test/debug accessors.
    int round() const;
    bool completed() const;

private:
    static constexpr int kWrongPressPenaltySeconds = 15;

    side1::ButtonMapping& mappingFor(Role role);
    const side1::ButtonMapping& mappingFor(Role role) const;
    Role activeRoleLocked() const;
    void advanceRoundLocked();
    void reshuffleMappingsLocked();

    mutable std::mutex mu_;
    std::mt19937_64 rng_;
    std::vector<side1::Color> sequence_;        // canonical color sequence
    int current_round_ = 1;                     // 1-based; odd -> A, even -> B
    int presses_in_round_ = 0;                  // correct presses so far this round
    side1::ButtonMapping mapping_a_{};
    side1::ButtonMapping mapping_b_{};
    int target_rounds_;
    bool completed_ = false;
};

}  // namespace defuse::game
