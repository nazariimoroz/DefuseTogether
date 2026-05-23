// Defuse Together — Side 3 (Wires) random configuration generator.
//
// Each session gets:
//   - 6 wires with random colors drawn from a fixed palette.
//   - A small ordered rule table (3-5 rules from a pool).
//   - The "correct" wire index, computed by evaluating the rules
//     top-to-bottom over the wire colors (first rule that matches wins).
//
// The view layer (partner_view) shows:
//   - Player A: the 6 wires and their colors.
//   - Player B: the rules in human-readable form (no correct index).

#pragma once

#include <nlohmann/json.hpp>

#include <random>
#include <string>
#include <vector>

namespace defuse::game::side3 {

enum class Color {
    Red,
    Blue,
    Yellow,
    Green,
    White,
    Black,
};

const char* colorName(Color c);

struct Wire {
    int index;
    Color color;
    bool cut = false;
};

// Conditions are evaluated against the wire color list. Each variant
// names the wire-color predicate; combined with an Action they form a Rule.
enum class ConditionKind {
    CountGreaterEqual,  // count(color_a) >= n
    CountGreater,       // count(color_a) > count(color_b)
    Has,                // any wire is color_a
    NoneOf,             // no wire is color_a
    Always,             // fallback (default branch)
};

enum class ActionKind {
    CutIndex,           // cut wire at index n  (0-based)
    CutFirstOfColor,    // cut the first wire of color_a
    CutLastOfColor,     // cut the last wire of color_a
};

struct Rule {
    ConditionKind cond;
    Color cond_color_a = Color::Red;
    Color cond_color_b = Color::Blue;
    int   cond_n = 0;

    ActionKind action;
    Color action_color = Color::Red;
    int   action_index = 0;

    // For partner_view (player B) — human-readable strings rendered server-side.
    std::string text_if;
    std::string text_then;
};

struct WiresConfig {
    std::vector<Wire> wires;   // size == 6
    std::vector<Rule> rules;   // size 3-5
    int correct_index = 0;     // [0, 5]
};

// Generate a fresh configuration; if `seed` is non-zero it is used for
// deterministic generation (useful in tests).
WiresConfig generate(std::uint64_t seed = 0);

// Compute which wire index the rules say should be cut, given a wire list.
int computeCorrectIndex(const std::vector<Wire>& wires, const std::vector<Rule>& rules);

}  // namespace defuse::game::side3
