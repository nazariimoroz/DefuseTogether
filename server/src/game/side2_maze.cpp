#include "side2_maze.h"

#include "session.h"                  // for Role
#include "../protocol/messages.h"

#include <utility>

namespace defuse::game {

namespace {

// Serialize a wall config as a list of [x, y, dir-string] triples for
// every cell side that has a wall. The client only needs to render walls
// it can see; duplication on shared edges is harmless and simplifies the
// renderer.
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

}  // namespace

Side2Maze::Side2Maze(side2::MazeState state) : state_(std::move(state)) {
    player_x_ = state_.start_x;
    player_y_ = state_.start_y;
}

int Side2Maze::playerX() const          { std::lock_guard l(mu_); return player_x_; }
int Side2Maze::playerY() const          { std::lock_guard l(mu_); return player_y_; }
int Side2Maze::activeConfigIndex() const{ std::lock_guard l(mu_); return active_config_; }
bool Side2Maze::completed() const       { std::lock_guard l(mu_); return completed_; }

nlohmann::json Side2Maze::viewFor(Role role) const {
    std::lock_guard lock(mu_);

    nlohmann::json common{
        {"side",       2},
        {"grid",       {{"w", state_.n}, {"h", state_.n}}},
        {"start_pos",  {state_.start_x, state_.start_y}},
        {"goal_pos",   {state_.goal_x,  state_.goal_y }},
        {"completed",  completed_},
    };

    if (role == Role::A) {
        common["role_in_side"] = "walker";
        common["player_pos"]   = {player_x_, player_y_};
        common["walls_current"] =
            wallsToJson(state_.configs[static_cast<std::size_t>(active_config_)], state_.n);
        return common;
    }

    // Player B (switcher) — sees the *next* config and no player marker.
    const int next_index = (active_config_ + 1)
        % static_cast<int>(state_.configs.size());
    common["role_in_side"] = "switcher";
    common["walls_next"]   =
        wallsToJson(state_.configs[static_cast<std::size_t>(next_index)], state_.n);
    common["config_count"] = static_cast<int>(state_.configs.size());
    return common;
}

std::optional<ActiveSide::Outcome>
Side2Maze::handleMessage(Role role, const std::string& type, const nlohmann::json& payload) {
    namespace proto = defuse::protocol;

    auto buildError = [&](const char* code, const char* msg) {
        return nlohmann::json{
            {"v", proto::kProtocolVersion},
            {"type", proto::msg::kError},
            {"payload", {{"code", code}, {"message", msg}}},
        };
    };

    std::lock_guard lock(mu_);
    if (completed_) return Outcome{};

    if (type == proto::msg::kMazeMove) {
        if (role != Role::A) {
            Outcome out;
            out.extra_broadcast = buildError("wrong_side", "only player A moves");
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

        const auto& cfg = state_.configs[static_cast<std::size_t>(active_config_)];
        if (!side2::canMove(cfg, state_.n, player_x_, player_y_, d)) {
            // Bumped a wall: small timer penalty, no movement.
            Outcome out;
            out.timer_penalty_seconds = kWallBlockedPenaltySeconds;
            return out;
        }

        player_x_ += side2::dx(d);
        player_y_ += side2::dy(d);

        Outcome out;
        out.changed = true;
        if (player_x_ == state_.goal_x && player_y_ == state_.goal_y) {
            completed_ = true;
            out.completed = true;
        }
        return out;
    }

    if (type == proto::msg::kWallToggle) {
        if (role != Role::B) {
            Outcome out;
            out.extra_broadcast = buildError("wrong_side", "only player B toggles walls");
            return out;
        }
        active_config_ = (active_config_ + 1)
            % static_cast<int>(state_.configs.size());
        Outcome out;
        out.changed = true;
        return out;
    }

    return std::nullopt;
}

}  // namespace defuse::game
