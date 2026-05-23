#include "wires_gen.h"

#include <algorithm>
#include <array>
#include <sstream>
#include <stdexcept>

namespace defuse::game::side3 {

const char* colorName(Color c) {
    switch (c) {
        case Color::Red:    return "red";
        case Color::Blue:   return "blue";
        case Color::Yellow: return "yellow";
        case Color::Green:  return "green";
        case Color::White:  return "white";
        case Color::Black:  return "black";
    }
    return "?";
}

namespace {

constexpr std::array<Color, 6> kPalette = {
    Color::Red, Color::Blue, Color::Yellow, Color::Green, Color::White, Color::Black,
};

int countColor(const std::vector<Wire>& wires, Color c) {
    int n = 0;
    for (const auto& w : wires) if (w.color == c) ++n;
    return n;
}

int firstOfColor(const std::vector<Wire>& wires, Color c) {
    for (const auto& w : wires) if (w.color == c) return w.index;
    return -1;
}

int lastOfColor(const std::vector<Wire>& wires, Color c) {
    int found = -1;
    for (const auto& w : wires) if (w.color == c) found = w.index;
    return found;
}

bool conditionMatches(const Rule& r, const std::vector<Wire>& wires) {
    switch (r.cond) {
        case ConditionKind::CountGreaterEqual:
            return countColor(wires, r.cond_color_a) >= r.cond_n;
        case ConditionKind::CountGreater:
            return countColor(wires, r.cond_color_a) > countColor(wires, r.cond_color_b);
        case ConditionKind::Has:
            return countColor(wires, r.cond_color_a) > 0;
        case ConditionKind::NoneOf:
            return countColor(wires, r.cond_color_a) == 0;
        case ConditionKind::Always:
            return true;
    }
    return false;
}

// Returns -1 if the action cannot be resolved (e.g. cut_first(red) when there
// are no red wires). The caller treats that as "rule does not apply" and falls
// through to the next rule.
int resolveAction(const Rule& r, const std::vector<Wire>& wires) {
    switch (r.action) {
        case ActionKind::CutIndex:
            if (r.action_index < 0 || r.action_index >= static_cast<int>(wires.size())) return -1;
            return r.action_index;
        case ActionKind::CutFirstOfColor:
            return firstOfColor(wires, r.action_color);
        case ActionKind::CutLastOfColor:
            return lastOfColor(wires, r.action_color);
    }
    return -1;
}

std::string colorWord(Color c) {
    return std::string(colorName(c));
}

void fillRuleText(Rule& r) {
    std::ostringstream is, ts;
    switch (r.cond) {
        case ConditionKind::CountGreaterEqual:
            is << "wires of color '" << colorWord(r.cond_color_a) << "' >= " << r.cond_n;
            break;
        case ConditionKind::CountGreater:
            is << "more '" << colorWord(r.cond_color_a) << "' than '" << colorWord(r.cond_color_b) << "'";
            break;
        case ConditionKind::Has:
            is << "any '" << colorWord(r.cond_color_a) << "' wire is present";
            break;
        case ConditionKind::NoneOf:
            is << "no '" << colorWord(r.cond_color_a) << "' wire";
            break;
        case ConditionKind::Always:
            is << "otherwise";
            break;
    }
    switch (r.action) {
        case ActionKind::CutIndex:
            ts << "cut wire #" << (r.action_index + 1);
            break;
        case ActionKind::CutFirstOfColor:
            ts << "cut the first '" << colorWord(r.action_color) << "' wire";
            break;
        case ActionKind::CutLastOfColor:
            ts << "cut the last '" << colorWord(r.action_color) << "' wire";
            break;
    }
    r.text_if = is.str();
    r.text_then = ts.str();
}

}  // namespace

int computeCorrectIndex(const std::vector<Wire>& wires, const std::vector<Rule>& rules) {
    for (const auto& r : rules) {
        if (!conditionMatches(r, wires)) continue;
        int idx = resolveAction(r, wires);
        if (idx >= 0) return idx;
    }
    // Final fallback: first wire.
    return wires.empty() ? 0 : wires.front().index;
}

WiresConfig generate(std::uint64_t seed) {
    std::mt19937_64 gen;
    if (seed == 0) {
        std::random_device rd;
        gen.seed((static_cast<std::uint64_t>(rd()) << 32) ^ rd());
    } else {
        gen.seed(seed);
    }

    // 1. Six random wires.
    WiresConfig cfg;
    cfg.wires.reserve(6);
    std::uniform_int_distribution<int> color_dist(0, static_cast<int>(kPalette.size()) - 1);
    for (int i = 0; i < 6; ++i) {
        cfg.wires.push_back(Wire{i, kPalette[color_dist(gen)], false});
    }

    // 2. Three to five rules: pick a random set of condition/action templates,
    //    shuffle, then append an Always-fallback so the rule list is total.
    auto pickColor = [&](Color excluded = static_cast<Color>(-1)) {
        Color c;
        do { c = kPalette[color_dist(gen)]; } while (c == excluded);
        return c;
    };

    std::vector<Rule> pool;

    {
        Rule r;
        r.cond = ConditionKind::CountGreaterEqual;
        r.cond_color_a = pickColor();
        r.cond_n = std::uniform_int_distribution<int>(2, 3)(gen);
        r.action = ActionKind::CutLastOfColor;
        r.action_color = r.cond_color_a;
        pool.push_back(r);
    }
    {
        Rule r;
        r.cond = ConditionKind::CountGreater;
        r.cond_color_a = pickColor();
        r.cond_color_b = pickColor(r.cond_color_a);
        r.action = ActionKind::CutFirstOfColor;
        r.action_color = r.cond_color_a;
        pool.push_back(r);
    }
    {
        Rule r;
        r.cond = ConditionKind::Has;
        r.cond_color_a = Color::White;
        r.action = ActionKind::CutFirstOfColor;
        r.action_color = Color::White;
        pool.push_back(r);
    }
    {
        Rule r;
        r.cond = ConditionKind::NoneOf;
        r.cond_color_a = pickColor();
        r.action = ActionKind::CutIndex;
        r.action_index = std::uniform_int_distribution<int>(0, 5)(gen);
        pool.push_back(r);
    }
    {
        Rule r;
        r.cond = ConditionKind::Has;
        r.cond_color_a = Color::Black;
        r.action = ActionKind::CutLastOfColor;
        r.action_color = Color::Black;
        pool.push_back(r);
    }

    std::shuffle(pool.begin(), pool.end(), gen);
    const int keep = std::uniform_int_distribution<int>(3, 4)(gen);
    cfg.rules.assign(pool.begin(), pool.begin() + keep);

    // Fallback rule: always cut the second wire.
    {
        Rule r;
        r.cond = ConditionKind::Always;
        r.action = ActionKind::CutIndex;
        r.action_index = 1;
        cfg.rules.push_back(r);
    }

    for (auto& r : cfg.rules) fillRuleText(r);

    cfg.correct_index = computeCorrectIndex(cfg.wires, cfg.rules);
    return cfg;
}

}  // namespace defuse::game::side3
