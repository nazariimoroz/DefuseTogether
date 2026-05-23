// Defuse Together — Side 4 (Quantum maze) generator.
//
// Two independent N x N mazes ("dimensions" A and B) plus a small set
// of portals in each. Stepping onto a portal teleports the avatar to a
// random portal in the *other* dimension. Start is in dimension A;
// goal is in dimension B, so the avatar must cross over at least once.
//
// We reuse side2's wall storage (MazeConfig + carve) so the rendering
// code already knows how to draw walls; quantum_gen just decorates the
// two configs with portals.

#pragma once

#include "../generators/maze_gen.h"

#include <cstdint>
#include <vector>

namespace defuse::game::side4q {

struct Portal {
    int x;
    int y;
};

struct Dimension {
    side2::MazeConfig walls;
    std::vector<Portal> portals;
};

struct QuantumState {
    int n = side2::kGridSize;
    Dimension dim_a;
    Dimension dim_b;
    int start_x = 0;
    int start_y = 0;
    int goal_x  = side2::kGridSize - 1;
    int goal_y  = side2::kGridSize - 1;
};

// `portals_per_dim` defaults to 3.
QuantumState generate(std::uint64_t seed = 0, int portals_per_dim = 3);

bool isPortal(const Dimension& dim, int x, int y);

}  // namespace defuse::game::side4q
