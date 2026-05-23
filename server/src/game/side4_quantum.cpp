#include "side4_quantum.h"

#include "session.h"                  // for Role
#include "../protocol/messages.h"

#include <utility>

namespace defuse::game {

namespace {

nlohmann::json wallsToJson(const side2::MazeConfig& cfg, int n) {
    nlohmann::json arr = nlohmann::json::array();
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const auto& sides =
                cfg.walls[static_cast<std::size_t>(y * n + x)];
            for (int d = 0; d < 4; ++d) {
                if (!sides[static_cast<std::size_t>(d)]) continue;
                arr.push_back({
                    {"x",   x},
                    {"y",   y},
                    {"dir", side2::dirName(static_cast<side2::Dir>(d))},
                });
            }
        }
    }
    return arr;
}

nlohmann::json portalsToJson(const std::vector<side4q::Portal>& portals) {
    nlohmann::json arr = nlohmann::json::array();
    int i = 0;
    for (const auto& p : portals) {
        arr.push_back({
            {"id",  "p" + std::to_string(++i)},
            {"pos", {p.x, p.y}},
        });
    }
    return arr;
}

const char* dimName(QuantumDim d) {
    return d == QuantumDim::A ? "A" : "B";
}

}  // namespace

Side4Quantum::Side4Quantum(side4q::QuantumState state) : state_(std::move(state)) {
    std::random_device rd;
    rng_.seed((static_cast<std::uint64_t>(rd()) << 32) ^ rd());
    avatar_x_ = state_.start_x;
    avatar_y_ = state_.start_y;
    avatar_dim_ = QuantumDim::A;
}

const side4q::Dimension& Side4Quantum::dimensionFor(QuantumDim d) const {
    return d == QuantumDim::A ? state_.dim_a : state_.dim_b;
}

QuantumDim Side4Quantum::dimensionFor(Role r) const {
    return r == Role::A ? QuantumDim::A : QuantumDim::B;
}

Role Side4Quantum::roleFor(QuantumDim d) const {
    return d == QuantumDim::A ? Role::A : Role::B;
}

QuantumDim Side4Quantum::avatarDim() const { std::lock_guard l(mu_); return avatar_dim_; }
int Side4Quantum::avatarX()       const { std::lock_guard l(mu_); return avatar_x_; }
int Side4Quantum::avatarY()       const { std::lock_guard l(mu_); return avatar_y_; }
bool Side4Quantum::completed()    const { std::lock_guard l(mu_); return completed_; }

void Side4Quantum::teleportLocked(std::mt19937_64& rng) {
    const QuantumDim other = (avatar_dim_ == QuantumDim::A) ? QuantumDim::B : QuantumDim::A;
    const auto& dest = dimensionFor(other);
    if (dest.portals.empty()) return;  // no exit -> stay put (defensive)
    std::uniform_int_distribution<std::size_t> pick(0, dest.portals.size() - 1);
    const auto& p = dest.portals[pick(rng)];
    avatar_dim_ = other;
    avatar_x_   = p.x;
    avatar_y_   = p.y;
}

nlohmann::json Side4Quantum::viewFor(Role role) const {
    std::lock_guard lock(mu_);

    const QuantumDim mine = dimensionFor(role);
    const auto& dim       = dimensionFor(mine);
    const bool controls   = (mine == avatar_dim_) && !completed_;

    nlohmann::json v{
        {"side",              4},
        {"grid",              {{"w", state_.n}, {"h", state_.n}}},
        {"your_dimension",    dimName(mine)},
        {"avatar_dimension",  dimName(avatar_dim_)},
        {"controlled_by",     dimName(avatar_dim_)},  // role label same as dim
        {"controls",          controls},
        {"walls",             wallsToJson(dim.walls, state_.n)},
        {"portals",           portalsToJson(dim.portals)},
        {"start_pos",         {state_.start_x, state_.start_y}},
        {"goal_dimension",    "B"},
        {"goal_pos",          {state_.goal_x, state_.goal_y}},
        {"completed",         completed_},
    };

    // Avatar marker is visible only on the dimension that currently holds it.
    if (avatar_dim_ == mine) {
        v["player_pos"] = nlohmann::json{avatar_x_, avatar_y_};
    } else {
        v["player_pos"] = nullptr;
    }
    return v;
}

std::optional<ActiveSide::Outcome>
Side4Quantum::handleMessage(Role role, const std::string& type, const nlohmann::json& payload) {
    namespace proto = defuse::protocol;
    if (type != proto::msg::kMazeMove) return std::nullopt;

    auto buildError = [&](const char* code, const char* msg) {
        return nlohmann::json{
            {"v", proto::kProtocolVersion},
            {"type", proto::msg::kError},
            {"payload", {{"code", code}, {"message", msg}}},
        };
    };

    std::lock_guard lock(mu_);
    if (completed_) return Outcome{};

    if (role != roleFor(avatar_dim_)) {
        Outcome out;
        out.extra_broadcast = buildError("not_your_turn", "your partner controls the avatar");
        return out;
    }

    side2::Dir d;
    std::string raw;
    if (auto it = payload.find("direction"); it != payload.end() && it->is_string()) {
        raw = it->get<std::string>();
    }
    if (!side2::parseDir(raw, d)) {
        Outcome out;
        out.extra_broadcast = buildError("invalid_input", "bad direction");
        return out;
    }

    const auto& dim = dimensionFor(avatar_dim_);
    if (!side2::canMove(dim.walls, state_.n, avatar_x_, avatar_y_, d)) {
        Outcome out;
        out.timer_penalty_seconds = kWallBlockedPenaltySeconds;
        return out;
    }

    avatar_x_ += side2::dx(d);
    avatar_y_ += side2::dy(d);

    // Goal check happens BEFORE portal teleport: only the bottom-right
    // of dim B is the actual exit, and a portal would just yank the
    // avatar away.
    if (avatar_dim_ == QuantumDim::B
        && avatar_x_ == state_.goal_x
        && avatar_y_ == state_.goal_y) {
        completed_ = true;
        Outcome out;
        out.changed = true;
        out.completed = true;
        return out;
    }

    if (side4q::isPortal(dim, avatar_x_, avatar_y_)) {
        teleportLocked(rng_);
    }

    Outcome out;
    out.changed = true;
    return out;
}

}  // namespace defuse::game
