#include "quantum_gen.h"

#include <algorithm>
#include <random>
#include <unordered_set>

namespace defuse::game::side4q {

bool isPortal(const Dimension& dim, int x, int y) {
    for (const auto& p : dim.portals) {
        if (p.x == x && p.y == y) return true;
    }
    return false;
}

namespace {

// Sprinkle `count` portals into random cells of an N x N dimension,
// avoiding `reserved` cell coordinates (start / goal).
std::vector<Portal> pickPortals(int n, int count, std::mt19937_64& rng,
                                const std::vector<Portal>& reserved) {
    std::unordered_set<int> taken;
    for (const auto& r : reserved) {
        taken.insert(r.y * n + r.x);
    }

    std::vector<Portal> out;
    out.reserve(static_cast<std::size_t>(count));
    std::uniform_int_distribution<int> dist(0, n * n - 1);
    int safety = 0;
    while (static_cast<int>(out.size()) < count && safety < 1000) {
        ++safety;
        const int c = dist(rng);
        if (taken.contains(c)) continue;
        taken.insert(c);
        out.push_back(Portal{c % n, c / n});
    }
    return out;
}

}  // namespace

QuantumState generate(std::uint64_t seed, int portals_per_dim) {
    if (portals_per_dim < 1) portals_per_dim = 1;

    // Reuse side2's generator for the two wall configs.
    auto seeded = seed;
    if (seeded == 0) {
        std::random_device rd;
        seeded = (static_cast<std::uint64_t>(rd()) << 32) ^ rd();
    }
    auto base = side2::generate(seeded, 2);

    std::mt19937_64 rng(seeded ^ 0xa5a5a5a5a5a5a5a5ULL);

    QuantumState st;
    st.n = base.n;
    st.start_x = base.start_x;
    st.start_y = base.start_y;
    st.goal_x  = base.goal_x;
    st.goal_y  = base.goal_y;

    st.dim_a.walls = std::move(base.configs[0]);
    st.dim_b.walls = std::move(base.configs[1]);

    // In dim A, reserve the start cell; in dim B, reserve the goal cell.
    st.dim_a.portals = pickPortals(st.n, portals_per_dim, rng,
                                   {Portal{st.start_x, st.start_y}});
    st.dim_b.portals = pickPortals(st.n, portals_per_dim, rng,
                                   {Portal{st.goal_x,  st.goal_y }});
    return st;
}

}  // namespace defuse::game::side4q
