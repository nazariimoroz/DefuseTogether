// Stage 3 — wires_gen tests.

#include "generators/wires_gen.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <set>

using namespace defuse::game::side3;

TEST_CASE("generate() returns 6 wires and a total rule list", "[wires]") {
    const auto cfg = generate(123u);

    REQUIRE(cfg.wires.size() == 6);
    for (int i = 0; i < 6; ++i) {
        CHECK(cfg.wires[static_cast<std::size_t>(i)].index == i);
        CHECK_FALSE(cfg.wires[static_cast<std::size_t>(i)].cut);
    }

    REQUIRE_FALSE(cfg.rules.empty());

    // The fallback rule is always appended last and is unconditional.
    CHECK(cfg.rules.back().cond == ConditionKind::Always);

    // No earlier rule should be Always (the fallback is unique).
    for (std::size_t i = 0; i + 1 < cfg.rules.size(); ++i) {
        CHECK(cfg.rules[i].cond != ConditionKind::Always);
    }

    // Each rule has human-readable text filled in.
    for (const auto& r : cfg.rules) {
        CHECK_FALSE(r.text_if.empty());
        CHECK_FALSE(r.text_then.empty());
    }
}

TEST_CASE("generate() is deterministic for a fixed seed", "[wires]") {
    const auto a = generate(0xDEADBEEFu);
    const auto b = generate(0xDEADBEEFu);

    REQUIRE(a.wires.size() == b.wires.size());
    for (std::size_t i = 0; i < a.wires.size(); ++i) {
        CHECK(a.wires[i].color == b.wires[i].color);
    }
    REQUIRE(a.rules.size() == b.rules.size());
    for (std::size_t i = 0; i < a.rules.size(); ++i) {
        CHECK(a.rules[i].cond == b.rules[i].cond);
        CHECK(a.rules[i].action == b.rules[i].action);
    }
    CHECK(a.correct_index == b.correct_index);
}

TEST_CASE("generate(seed=0) varies between calls", "[wires]") {
    // Five draws should produce at least two distinct correct indices
    // OR at least two distinct color sequences. (The probability of all
    // five being identical is negligible.)
    std::set<int>         indices;
    std::set<std::string> color_sigs;
    for (int i = 0; i < 5; ++i) {
        const auto cfg = generate();
        indices.insert(cfg.correct_index);
        std::string sig;
        for (const auto& w : cfg.wires) sig += colorName(w.color)[0];
        color_sigs.insert(sig);
    }
    CHECK((indices.size() > 1 || color_sigs.size() > 1));
}

TEST_CASE("computeCorrectIndex returns the wire each rule kind selects", "[wires]") {
    using V = std::vector<Wire>;
    V wires = {
        {0, Color::Red,    false},
        {1, Color::Blue,   false},
        {2, Color::Red,    false},
        {3, Color::White,  false},
        {4, Color::Yellow, false},
        {5, Color::Black,  false},
    };

    SECTION("CountGreaterEqual matches when count meets threshold") {
        Rule r;
        r.cond = ConditionKind::CountGreaterEqual;
        r.cond_color_a = Color::Red;
        r.cond_n = 2;
        r.action = ActionKind::CutLastOfColor;
        r.action_color = Color::Red;
        CHECK(computeCorrectIndex(wires, {r}) == 2);  // last red is index 2
    }

    SECTION("CountGreater compares two colors") {
        Rule r;
        r.cond = ConditionKind::CountGreater;
        r.cond_color_a = Color::Red;
        r.cond_color_b = Color::Blue;
        r.action = ActionKind::CutFirstOfColor;
        r.action_color = Color::Red;
        CHECK(computeCorrectIndex(wires, {r}) == 0);
    }

    SECTION("Has triggers when any wire matches") {
        Rule r;
        r.cond = ConditionKind::Has;
        r.cond_color_a = Color::White;
        r.action = ActionKind::CutFirstOfColor;
        r.action_color = Color::White;
        CHECK(computeCorrectIndex(wires, {r}) == 3);
    }

    SECTION("NoneOf triggers when no wire matches") {
        Rule r;
        r.cond = ConditionKind::NoneOf;
        r.cond_color_a = Color::Green;  // none in the fixture
        r.action = ActionKind::CutIndex;
        r.action_index = 5;
        CHECK(computeCorrectIndex(wires, {r}) == 5);
    }

    SECTION("Always rule always fires") {
        Rule r;
        r.cond = ConditionKind::Always;
        r.action = ActionKind::CutIndex;
        r.action_index = 4;
        CHECK(computeCorrectIndex(wires, {r}) == 4);
    }
}

TEST_CASE("computeCorrectIndex falls through unresolved actions", "[wires]") {
    std::vector<Wire> wires = {
        {0, Color::Red, false},
        {1, Color::Red, false},
    };

    Rule unresolvable;
    unresolvable.cond = ConditionKind::Has;
    unresolvable.cond_color_a = Color::Red;
    // CutFirstOfColor(Blue) cannot resolve — no blue wires.
    unresolvable.action = ActionKind::CutFirstOfColor;
    unresolvable.action_color = Color::Blue;

    Rule fallback;
    fallback.cond = ConditionKind::Always;
    fallback.action = ActionKind::CutIndex;
    fallback.action_index = 1;

    // First rule matches the condition but its action can't pick a wire,
    // so evaluation falls through to the fallback.
    CHECK(computeCorrectIndex(wires, {unresolvable, fallback}) == 1);
}

TEST_CASE("generated correct_index matches re-computation", "[wires]") {
    for (std::uint64_t seed : {1u, 7u, 42u, 1234u, 99999u}) {
        const auto cfg = generate(seed);
        CHECK(cfg.correct_index == computeCorrectIndex(cfg.wires, cfg.rules));
    }
}
