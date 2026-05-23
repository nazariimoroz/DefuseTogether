#include "maze_gen.h"

#include <algorithm>
#include <queue>
#include <random>

namespace defuse::game::side2 {

const char* dirName(Dir d) {
    switch (d) {
        case Dir::N: return "up";
        case Dir::E: return "right";
        case Dir::S: return "down";
        case Dir::W: return "left";
    }
    return "?";
}

bool parseDir(const std::string& s, Dir& out) {
    if (s == "up")    { out = Dir::N; return true; }
    if (s == "right") { out = Dir::E; return true; }
    if (s == "down")  { out = Dir::S; return true; }
    if (s == "left")  { out = Dir::W; return true; }
    return false;
}

Dir opposite(Dir d) {
    switch (d) {
        case Dir::N: return Dir::S;
        case Dir::E: return Dir::W;
        case Dir::S: return Dir::N;
        case Dir::W: return Dir::E;
    }
    return Dir::N;
}

int dx(Dir d) {
    switch (d) {
        case Dir::E: return  1;
        case Dir::W: return -1;
        default:     return  0;
    }
}

int dy(Dir d) {
    switch (d) {
        case Dir::N: return -1;
        case Dir::S: return  1;
        default:     return  0;
    }
}

namespace {

int idx(int n, int x, int y) { return y * n + x; }

void setWall(MazeConfig& cfg, int n, int x, int y, Dir d, bool value) {
    cfg.walls[static_cast<std::size_t>(idx(n, x, y))][static_cast<std::size_t>(static_cast<int>(d))] = value;
    const int nx = x + dx(d), ny = y + dy(d);
    if (nx >= 0 && nx < n && ny >= 0 && ny < n) {
        cfg.walls[static_cast<std::size_t>(idx(n, nx, ny))]
                [static_cast<std::size_t>(static_cast<int>(opposite(d)))] = value;
    }
}

// Carve a maze starting with all walls present, using randomized iterative
// DFS to remove walls along a spanning tree. Result: every cell is
// reachable from every other (the maze is a tree of corridors with no
// loops). We then knock out a couple of extra walls so there is more than
// one path through, which makes wall-toggle plays meaningful.
MazeConfig carve(int n, std::mt19937_64& rng) {
    MazeConfig cfg;
    cfg.walls.assign(static_cast<std::size_t>(n * n), {true, true, true, true});

    std::vector<std::vector<int>> visited(static_cast<std::size_t>(n),
                                          std::vector<int>(static_cast<std::size_t>(n), 0));
    std::vector<std::pair<int,int>> stack;
    stack.emplace_back(0, 0);
    visited[0][0] = 1;

    const std::array<Dir, 4> dirs = {Dir::N, Dir::E, Dir::S, Dir::W};
    while (!stack.empty()) {
        const auto [x, y] = stack.back();
        std::array<Dir, 4> shuffled = dirs;
        std::shuffle(shuffled.begin(), shuffled.end(), rng);

        bool moved = false;
        for (auto d : shuffled) {
            const int nx = x + dx(d), ny = y + dy(d);
            if (nx < 0 || nx >= n || ny < 0 || ny >= n) continue;
            if (visited[static_cast<std::size_t>(ny)][static_cast<std::size_t>(nx)]) continue;
            setWall(cfg, n, x, y, d, false);
            visited[static_cast<std::size_t>(ny)][static_cast<std::size_t>(nx)] = 1;
            stack.emplace_back(nx, ny);
            moved = true;
            break;
        }
        if (!moved) stack.pop_back();
    }

    // Punch out a handful of extra walls (at random) so the maze is not a
    // pure tree — gives the toggler something to play with.
    std::uniform_int_distribution<int> cell_dist(0, n * n - 1);
    std::uniform_int_distribution<int> dir_dist(0, 3);
    const int extra = std::max(2, (n * n) / 6);
    for (int i = 0; i < extra; ++i) {
        const int c = cell_dist(rng);
        const int x = c % n;
        const int y = c / n;
        const auto d = static_cast<Dir>(dir_dist(rng));
        const int nx = x + dx(d), ny = y + dy(d);
        if (nx < 0 || nx >= n || ny < 0 || ny >= n) continue;
        setWall(cfg, n, x, y, d, false);
    }

    return cfg;
}

}  // namespace

bool hasWall(const MazeConfig& cfg, int n, int x, int y, Dir d) {
    if (x < 0 || x >= n || y < 0 || y >= n) return true;
    return cfg.walls[static_cast<std::size_t>(idx(n, x, y))]
                   [static_cast<std::size_t>(static_cast<int>(d))];
}

bool canMove(const MazeConfig& cfg, int n, int x, int y, Dir d) {
    const int nx = x + dx(d), ny = y + dy(d);
    if (nx < 0 || nx >= n || ny < 0 || ny >= n) return false;
    return !hasWall(cfg, n, x, y, d);
}

bool isReachable(const MazeConfig& cfg, int n, int sx, int sy, int gx, int gy) {
    std::vector<int> seen(static_cast<std::size_t>(n * n), 0);
    std::queue<std::pair<int,int>> q;
    q.emplace(sx, sy);
    seen[static_cast<std::size_t>(idx(n, sx, sy))] = 1;
    while (!q.empty()) {
        const auto [x, y] = q.front();
        q.pop();
        if (x == gx && y == gy) return true;
        for (auto d : {Dir::N, Dir::E, Dir::S, Dir::W}) {
            if (!canMove(cfg, n, x, y, d)) continue;
            const int nx = x + dx(d), ny = y + dy(d);
            auto& slot = seen[static_cast<std::size_t>(idx(n, nx, ny))];
            if (slot) continue;
            slot = 1;
            q.emplace(nx, ny);
        }
    }
    return false;
}

MazeState generate(std::uint64_t seed, int configurations) {
    std::mt19937_64 rng;
    if (seed == 0) {
        std::random_device rd;
        rng.seed((static_cast<std::uint64_t>(rd()) << 32) ^ rd());
    } else {
        rng.seed(seed);
    }

    if (configurations < 2) configurations = 2;

    MazeState state;
    state.n = kGridSize;
    state.start_x = 0;
    state.start_y = 0;
    state.goal_x  = kGridSize - 1;
    state.goal_y  = kGridSize - 1;
    state.configs.reserve(static_cast<std::size_t>(configurations));

    // Generate `configurations` mazes; each is independently solvable.
    while (static_cast<int>(state.configs.size()) < configurations) {
        auto cfg = carve(state.n, rng);
        if (isReachable(cfg, state.n, state.start_x, state.start_y,
                        state.goal_x, state.goal_y)) {
            state.configs.push_back(std::move(cfg));
        }
    }
    return state;
}

}  // namespace defuse::game::side2
