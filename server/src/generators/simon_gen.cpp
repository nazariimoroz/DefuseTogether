#include "simon_gen.h"

#include <algorithm>

namespace defuse::game::side1 {

const char* colorName(Color c) {
    switch (c) {
        case Color::Red:    return "red";
        case Color::Green:  return "green";
        case Color::Blue:   return "blue";
        case Color::Yellow: return "yellow";
    }
    return "?";
}

Color randomColor(std::mt19937_64& rng) {
    std::uniform_int_distribution<int> dist(0, kButtonCount - 1);
    return static_cast<Color>(dist(rng));
}

ButtonMapping randomMapping(std::mt19937_64& rng) {
    ButtonMapping m{ Color::Red, Color::Green, Color::Blue, Color::Yellow };
    std::shuffle(m.begin(), m.end(), rng);
    return m;
}

}  // namespace defuse::game::side1
