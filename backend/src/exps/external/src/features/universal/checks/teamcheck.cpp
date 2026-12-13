#include "dm.hpp"

namespace checks {

bool sameTeam(uintptr_t player, uintptr_t local) {
    auto team = memory::read<uintptr_t>(local + Offsets::Player::Team);
    return memory::valid(team) && team == memory::read<uintptr_t>(player + Offsets::Player::Team);
}

}
