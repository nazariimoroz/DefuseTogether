// Defuse Together — Side 2 (Wall-toggle maze) active-side implementation.
//
// Player A (the walker) navigates a grid from (0,0) to the bottom-right
// goal. Player B (the switcher) cycles the active wall configuration.
//
// Information asymmetry:
//   - A receives the *current* config's walls plus their own position.
//   - B receives the *next* config's walls (what walls would appear if
//     they pressed the toggle right now) and the player position is
//     hidden — A has to describe where they are out loud.

#pragma once

#include "active_side.h"
#include "../generators/maze_gen.h"

#include <mutex>

namespace defuse::game {

class Side2Maze final : public ActiveSide {
public:
    explicit Side2Maze(side2::MazeState state);

    int sideId() const override { return 2; }
    nlohmann::json viewFor(Role role) const override;
    std::optional<Outcome> handleMessage(Role role,
                                         const std::string& type,
                                         const nlohmann::json& payload) override;

    // Test/debug accessors.
    int playerX() const;
    int playerY() const;
    int activeConfigIndex() const;
    bool completed() const;

private:
    static constexpr int kWallBlockedPenaltySeconds = 5;

    mutable std::mutex mu_;
    side2::MazeState state_;
    int player_x_ = 0;
    int player_y_ = 0;
    int active_config_ = 0;
    bool completed_ = false;
};

}  // namespace defuse::game
