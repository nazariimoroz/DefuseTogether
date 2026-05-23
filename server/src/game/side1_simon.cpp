#include "side1_simon.h"

#include "session.h"                  // for Role
#include "../protocol/messages.h"

#include <utility>

namespace defuse::game {

namespace {

nlohmann::json sequenceToJson(const std::vector<side1::Color>& seq) {
    nlohmann::json arr = nlohmann::json::array();
    for (auto c : seq) arr.push_back(side1::colorName(c));
    return arr;
}

nlohmann::json buttonsToJson(const side1::ButtonMapping& m) {
    nlohmann::json arr = nlohmann::json::array();
    for (std::size_t i = 0; i < m.size(); ++i) {
        arr.push_back({
            {"id",    static_cast<int>(i)},
            {"color", side1::colorName(m[i])},
        });
    }
    return arr;
}

}  // namespace

Side1Simon::Side1Simon(int target_rounds) : target_rounds_(target_rounds) {
    std::random_device rd;
    rng_.seed((static_cast<std::uint64_t>(rd()) << 32) ^ rd());

    sequence_.push_back(side1::randomColor(rng_));
    mapping_a_ = side1::randomMapping(rng_);
    mapping_b_ = side1::randomMapping(rng_);
}

side1::ButtonMapping& Side1Simon::mappingFor(Role role) {
    return role == Role::A ? mapping_a_ : mapping_b_;
}

const side1::ButtonMapping& Side1Simon::mappingFor(Role role) const {
    return role == Role::A ? mapping_a_ : mapping_b_;
}

Role Side1Simon::activeRoleLocked() const {
    return (current_round_ % 2 == 1) ? Role::A : Role::B;
}

void Side1Simon::reshuffleMappingsLocked() {
    mapping_a_ = side1::randomMapping(rng_);
    mapping_b_ = side1::randomMapping(rng_);
}

void Side1Simon::advanceRoundLocked() {
    ++current_round_;
    presses_in_round_ = 0;
    if (current_round_ > target_rounds_) {
        completed_ = true;
        return;
    }
    sequence_.push_back(side1::randomColor(rng_));
    reshuffleMappingsLocked();
}

int Side1Simon::round() const {
    std::lock_guard lock(mu_);
    return current_round_;
}

bool Side1Simon::completed() const {
    std::lock_guard lock(mu_);
    return completed_;
}

nlohmann::json Side1Simon::viewFor(Role role) const {
    std::lock_guard lock(mu_);
    const bool your_turn = (role == activeRoleLocked()) && !completed_;
    return nlohmann::json{
        {"side",             1},
        {"round",            current_round_},
        {"target_rounds",    target_rounds_},
        {"buttons",          buttonsToJson(mappingFor(role))},
        {"sequence_to_show", sequenceToJson(sequence_)},
        {"your_turn",        your_turn},
        {"active_role",      role == Role::A ? "A" : "B"},  // self
        {"turn_role",        activeRoleLocked() == Role::A ? "A" : "B"},
        {"presses_done",     presses_in_round_},
        {"completed",        completed_},
    };
}

std::optional<ActiveSide::Outcome>
Side1Simon::handleMessage(Role role, const std::string& type, const nlohmann::json& payload) {
    namespace proto = defuse::protocol;
    if (type != proto::msg::kSimonPress) return std::nullopt;

    std::lock_guard lock(mu_);

    if (completed_) {
        return Outcome{};  // ignore late presses
    }
    if (role != activeRoleLocked()) {
        Outcome out;
        out.extra_broadcast = nlohmann::json{
            {"v", proto::kProtocolVersion},
            {"type", proto::msg::kError},
            {"payload", {{"code", "not_your_turn"}, {"message", "wait for your round"}}},
        };
        return out;
    }

    int local_id = -1;
    if (auto it = payload.find("button_index"); it != payload.end() && it->is_number_integer()) {
        local_id = it->get<int>();
    }
    if (local_id < 0 || local_id >= side1::kButtonCount) {
        Outcome out;
        out.extra_broadcast = nlohmann::json{
            {"v", proto::kProtocolVersion},
            {"type", proto::msg::kError},
            {"payload", {{"code", "invalid_input"}, {"message", "button_index out of range"}}},
        };
        return out;
    }

    const auto pressed_color  = mappingFor(role)[static_cast<std::size_t>(local_id)];
    const auto expected_color = sequence_[static_cast<std::size_t>(presses_in_round_)];

    Outcome out;
    out.changed = true;

    if (pressed_color != expected_color) {
        // Wrong press: penalty, reset within the round, reshuffle layouts
        // so the player can't memorize positions during retry.
        presses_in_round_ = 0;
        reshuffleMappingsLocked();
        out.timer_penalty_seconds = kWrongPressPenaltySeconds;
        return out;
    }

    ++presses_in_round_;
    if (presses_in_round_ >= static_cast<int>(sequence_.size())) {
        advanceRoundLocked();
        if (completed_) {
            out.completed = true;
        }
    }
    return out;
}

}  // namespace defuse::game
