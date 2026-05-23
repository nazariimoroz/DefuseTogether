// Defuse Together — Side 4 (Quantum maze) active-side implementation.
//
// Two mazes live in parallel. The avatar exists in exactly one of them
// at a time; whichever player owns that dimension is the active
// controller. Each player always sees their own dimension; the avatar
// marker is visible only on the client whose dimension currently holds
// the avatar. Stepping onto a portal teleports the avatar to a random
// portal in the *other* dimension and hands control to that dimension's
// player.

#pragma once

#include "active_side.h"
#include "../generators/quantum_gen.h"
#include "../generators/maze_gen.h"

#include <mutex>
#include <random>

namespace defuse::game {

enum class QuantumDim {
    A = 0,
    B = 1,
};

class Side4Quantum final : public ActiveSide {
public:
    explicit Side4Quantum(side4q::QuantumState state);

    int sideId() const override { return 4; }
    nlohmann::json viewFor(Role role) const override;
    std::optional<Outcome> handleMessage(Role role,
                                         const std::string& type,
                                         const nlohmann::json& payload) override;

    // Test/debug accessors.
    QuantumDim avatarDim() const;
    int avatarX() const;
    int avatarY() const;
    bool completed() const;

private:
    static constexpr int kWallBlockedPenaltySeconds = 5;

    const side4q::Dimension& dimensionFor(QuantumDim d) const;
    QuantumDim dimensionFor(Role r) const;     // each Role owns one dimension
    Role roleFor(QuantumDim d) const;          // inverse of dimensionFor(Role)
    void teleportLocked(std::mt19937_64& rng);

    mutable std::mutex mu_;
    side4q::QuantumState state_;
    std::mt19937_64 rng_;
    QuantumDim avatar_dim_ = QuantumDim::A;
    int avatar_x_ = 0;
    int avatar_y_ = 0;
    bool completed_ = false;
};

}  // namespace defuse::game
