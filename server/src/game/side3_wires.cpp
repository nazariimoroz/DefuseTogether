#include "side3_wires.h"

#include "session.h"            // for Role enum
#include "../protocol/messages.h"

#include <utility>

namespace defuse::game {

namespace {

nlohmann::json wireListJson(const std::vector<side3::Wire>& wires) {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& w : wires) {
        arr.push_back({
            {"index", w.index},
            {"color", side3::colorName(w.color)},
            {"cut",   w.cut},
        });
    }
    return arr;
}

nlohmann::json rulesJson(const std::vector<side3::Rule>& rules) {
    nlohmann::json arr = nlohmann::json::array();
    int id = 1;
    for (const auto& r : rules) {
        arr.push_back({
            {"id",   id++},
            {"if",   r.text_if},
            {"then", r.text_then},
        });
    }
    return arr;
}

}  // namespace

Side3Wires::Side3Wires(side3::WiresConfig cfg) : cfg_(std::move(cfg)) {}

nlohmann::json Side3Wires::viewFor(Role role) const {
    std::lock_guard lock(mu_);
    if (role == Role::A) {
        return nlohmann::json{
            {"side",         3},
            {"role_in_side", "cutter"},
            {"wires",        wireListJson(cfg_.wires)},
            {"completed",    completed_},
        };
    }
    return nlohmann::json{
        {"side",         3},
        {"role_in_side", "manual"},
        {"rules",        rulesJson(cfg_.rules)},
        {"rules_order",  "evaluate top-to-bottom; first matching rule wins"},
        {"completed",    completed_},
    };
}

std::optional<ActiveSide::Outcome>
Side3Wires::handleMessage(Role role, const std::string& type, const nlohmann::json& payload) {
    namespace proto = defuse::protocol;
    if (type != proto::msg::kWireCut) return std::nullopt;

    if (role != Role::A) {
        // B sees rules, not wires; reject so the WS layer turns this into an error.
        Outcome out;
        out.extra_broadcast = nlohmann::json{
            {"v", proto::kProtocolVersion},
            {"type", proto::msg::kError},
            {"payload", {{"code", "wrong_side"}, {"message", "only player A cuts wires"}}},
        };
        return out;
    }

    int idx = -1;
    if (auto it = payload.find("wire_index"); it != payload.end() && it->is_number_integer()) {
        idx = it->get<int>();
    }
    if (idx < 0 || idx >= static_cast<int>(cfg_.wires.size())) {
        Outcome out;
        out.extra_broadcast = nlohmann::json{
            {"v", proto::kProtocolVersion},
            {"type", proto::msg::kError},
            {"payload", {{"code", "invalid_input"}, {"message", "wire_index out of range"}}},
        };
        return out;
    }

    std::lock_guard lock(mu_);
    if (completed_) {
        Outcome out;
        return out;  // ignore late presses
    }

    auto& wire = cfg_.wires[static_cast<std::size_t>(idx)];
    if (wire.cut) {
        Outcome out;
        return out;  // no-op; already cut
    }
    wire.cut = true;

    Outcome out;
    out.changed = true;

    if (idx == cfg_.correct_index) {
        completed_ = true;
        out.completed = true;
    } else {
        out.timer_penalty_seconds = kWrongCutPenaltySeconds;
    }
    return out;
}

}  // namespace defuse::game
