// Defuse Together — Side 2 (Wall-toggle maze) generator.
//
// The maze is an N x N grid of cells (default 6 x 6) with walls between
// adjacent cells. A session gets two or more MazeConfigs that the wall
// toggler cycles through; each config independently has a path from
// start (0,0) to goal (N-1, N-1) so the puzzle is always solvable, but
// the *fastest* path generally requires switching configs at the right
// moments.
//
// Wall storage is per-cell with four sides (N/E/S/W). Walls between
// adjacent cells are stored symmetrically (E of (x,y) == W of (x+1,y))
// so a single lookup answers "can I move from cell X in direction D".

#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace defuse::game::side2 {

inline constexpr int kGridSize = 6;

enum class Dir : int {
    N = 0,
    E = 1,
    S = 2,
    W = 3,
};

const char* dirName(Dir d);
bool parseDir(const std::string& s, Dir& out);
Dir opposite(Dir d);
int dx(Dir d);
int dy(Dir d);

struct MazeConfig {
    // walls[y * N + x][dir] -> true if there is a wall on that side of cell (x,y).
    std::vector<std::array<bool, 4>> walls;
};

struct MazeState {
    int n = kGridSize;
    int start_x = 0;
    int start_y = 0;
    int goal_x  = kGridSize - 1;
    int goal_y  = kGridSize - 1;
    std::vector<MazeConfig> configs;  // size >= 2
};

MazeState generate(std::uint64_t seed = 0, int configurations = 2);

// Returns true if there is a wall on side `d` of cell (x,y) in `cfg`.
// Cells outside the grid are treated as walled.
bool hasWall(const MazeConfig& cfg, int n, int x, int y, Dir d);

// True if moving from (x,y) in direction `d` is allowed: target cell
// must be inside the grid and the dividing wall must be absent.
bool canMove(const MazeConfig& cfg, int n, int x, int y, Dir d);

// BFS reachability check from (sx,sy) to (gx,gy) in a given config.
bool isReachable(const MazeConfig& cfg, int n, int sx, int sy, int gx, int gy);

}  // namespace defuse::game::side2
