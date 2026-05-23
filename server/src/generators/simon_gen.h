// Defuse Together — Side 1 (Simon Says) helpers.
//
// Four colored buttons. The server holds a canonical sequence of colors
// that grows each round; players alternate rounds (A on round 1, B on
// round 2, A on round 3, ...). At the start of every round, each player
// gets an independently shuffled mapping from button id (0-3) to color,
// so "press the third button" is not stable across rounds nor between
// the two clients.

#pragma once

#include <array>
#include <cstdint>
#include <random>

namespace defuse::game::side1 {

enum class Color {
    Red    = 0,
    Green  = 1,
    Blue   = 2,
    Yellow = 3,
};

inline constexpr int kButtonCount = 4;

const char* colorName(Color c);

// Mapping from local button id (0-3) -> canonical Color.
// Always a permutation of {Red, Green, Blue, Yellow}.
using ButtonMapping = std::array<Color, static_cast<std::size_t>(kButtonCount)>;

// Pick a random color (used to extend the canonical sequence).
Color randomColor(std::mt19937_64& rng);

// Random permutation of the four colors.
ButtonMapping randomMapping(std::mt19937_64& rng);

}  // namespace defuse::game::side1
