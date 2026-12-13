#include "dm.hpp"

namespace usejumppower {

bool get(uintptr_t inst) {
    return memory::read<bool>(inst + Offsets::Humanoid::UseJumpPower);
}

bool set(uintptr_t inst, bool value) {
    if (!memory::valid(inst))
        return false;

    return memory::write(inst + Offsets::Humanoid::UseJumpPower, value);
}

void run(uintptr_t inst) {
    api::store().set<bool>("usejumppower", inst, Offsets::Humanoid::UseJumpPower);
}

}
