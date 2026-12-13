#include "dm.hpp"

namespace checks {

bool alive(uintptr_t humanoid) {
    float health = 0;
    return memory::read(humanoid + Offsets::Humanoid::Health, &health, sizeof(health)) && health > 0;
}

}
