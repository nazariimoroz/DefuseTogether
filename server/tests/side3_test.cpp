// Stage 3 — Side3Wires state machine tests.

#include "game/side3_wires.h"
#include "game/session.h"           // for Role
#include "generators/wires_gen.h"
#include "protocol/messages.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include <vector>

using nlohmann::json;
namespace proto = defuse::protocol;
using defuse::game::Role;
using defuse::game::Side3Wires;
namespace s3 = defuse::game::side3;

namespace {

// Build a minimal deterministic config with a known correct_index.
// Rule: always cut wire #target_index.
s3::WiresConfig fixedConfig(int target_index) {
    s3::WiresConfig cfg;
    for (int i = 0; i < 6; ++i) {
        cfg.wires.push_back(s3::Wire{i, s3::Color::Red, false});
    }
    s3::Rule r;
    r.cond = s3::ConditionKind::Always;
    r.action = s3::ActionKind::CutIndex;
    r.action_index = target_index;
    r.text_if = "always";
    r.text_then = "cut " + std::to_string(target_index + 1);
    cfg.rules.push_back(r);
    cfg.correct_index = target_index;
    return cfg;
}

}  // namespace

TEST_CASE("Side3Wires.viewFor does not leak the correct index", "[side3]") {
    Side3Wires side(fixedConfig(2));
    const auto vA = side.viewFor(Role::A);
    const auto vB = side.viewFor(Role::B);
    CHECK_FALSE(vA.contains("correct_index"));
    CHECK_FALSE(vB.contains("correct_index"));

    // Player A gets wires, player B gets rules.
    CHECK(vA["role_in_side"] == "cutter");
    CHECK(vA["wires"].is_array());
    CHECK_FALSE(vA.contains("rules"));

    CHECK(vB["role_in_side"] == "manual");
    CHECK(vB["rules"].is_array());
    CHECK_FALSE(vB.contains("wires"));
}

TEST_CASE("Side3Wires completes on the correct wire", "[side3]") {
    Side3Wires side(fixedConfig(3));
    const auto out = side.handleMessage(Role::A, proto::msg::kWireCut,
                                        json{{"wire_index", 3}});
    REQUIRE(out.has_value());
    CHECK(out->changed);
    CHECK(out->completed);
    CHECK(out->timer_penalty_seconds == 0);
    CHECK(side.completed());

    // The wire is now marked cut in the view.
    const auto v = side.viewFor(Role::A);
    CHECK(v["wires"][3]["cut"] == true);
}

TEST_CASE("Side3Wires penalises a wrong cut", "[side3]") {
    Side3Wires side(fixedConfig(3));
    const auto out = side.handleMessage(Role::A, proto::msg::kWireCut,
                                        json{{"wire_index", 0}});
    REQUIRE(out.has_value());
    CHECK(out->changed);
    CHECK_FALSE(out->completed);
    CHECK(out->timer_penalty_seconds == 30);
    CHECK_FALSE(side.completed());

    // The wrong wire is still recorded as cut so the UI shows it.
    const auto v = side.viewFor(Role::A);
    CHECK(v["wires"][0]["cut"] == true);
}

TEST_CASE("Side3Wires rejects cuts from player B", "[side3]") {
    Side3Wires side(fixedConfig(3));
    const auto out = side.handleMessage(Role::B, proto::msg::kWireCut,
                                        json{{"wire_index", 3}});
    REQUIRE(out.has_value());
    REQUIRE(out->extra_broadcast.has_value());
    CHECK((*out->extra_broadcast)["type"] == "error");
    CHECK((*out->extra_broadcast)["payload"]["code"] == "wrong_side");
    CHECK_FALSE(side.completed());
}

TEST_CASE("Side3Wires rejects unknown message types", "[side3]") {
    Side3Wires side(fixedConfig(3));
    const auto out = side.handleMessage(Role::A, "simon_press",
                                        json{{"button_index", 0}});
    CHECK_FALSE(out.has_value());
}

TEST_CASE("Side3Wires validates wire_index range", "[side3]") {
    Side3Wires side(fixedConfig(3));
    const auto out = side.handleMessage(Role::A, proto::msg::kWireCut,
                                        json{{"wire_index", 99}});
    REQUIRE(out.has_value());
    REQUIRE(out->extra_broadcast.has_value());
    CHECK((*out->extra_broadcast)["payload"]["code"] == "invalid_input");
}

TEST_CASE("Side3Wires ignores presses after completion", "[side3]") {
    Side3Wires side(fixedConfig(3));
    REQUIRE(side.handleMessage(Role::A, proto::msg::kWireCut,
                               json{{"wire_index", 3}})->completed);

    const auto out = side.handleMessage(Role::A, proto::msg::kWireCut,
                                        json{{"wire_index", 0}});
    REQUIRE(out.has_value());
    CHECK_FALSE(out->changed);
    CHECK_FALSE(out->completed);
    CHECK(out->timer_penalty_seconds == 0);
}

TEST_CASE("Side3Wires treats double-cuts on the same wire as no-ops", "[side3]") {
    Side3Wires side(fixedConfig(3));
    // Wrong cut.
    auto first = side.handleMessage(Role::A, proto::msg::kWireCut,
                                    json{{"wire_index", 1}});
    REQUIRE(first.has_value());
    CHECK(first->changed);

    // Same wire again — already cut.
    auto second = side.handleMessage(Role::A, proto::msg::kWireCut,
                                     json{{"wire_index", 1}});
    REQUIRE(second.has_value());
    CHECK_FALSE(second->changed);
    CHECK_FALSE(second->completed);
    CHECK(second->timer_penalty_seconds == 0);
}
