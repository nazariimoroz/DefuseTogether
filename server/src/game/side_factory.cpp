#include "side_factory.h"

#include "side1_simon.h"
#include "side2_maze.h"
#include "side3_wires.h"
#include "side4_quantum.h"

#include "../generators/maze_gen.h"
#include "../generators/quantum_gen.h"
#include "../generators/wires_gen.h"

namespace defuse::game {

std::shared_ptr<ActiveSide> createSide(int side_id) {
    switch (side_id) {
        case 1:
            return std::make_shared<Side1Simon>();
        case 2:
            return std::make_shared<Side2Maze>(side2::generate());
        case 3:
            return std::make_shared<Side3Wires>(side3::generate());
        case 4:
            return std::make_shared<Side4Quantum>(side4q::generate());
        default:
            return nullptr;
    }
}

}  // namespace defuse::game
