#include "dm.hpp"

namespace jumpheight {

float get(uintptr_t inst) {
    return memory::read<float>(inst + Offsets::Humanoid::JumpHeight);
}

bool set(uintptr_t inst, float value) {
    if (!memory::valid(inst))
        return false;

    return memory::write(inst + Offsets::Humanoid::JumpHeight, value);
}

void run(uintptr_t inst) {
    api::store().set("jumpheight", inst, Offsets::Humanoid::JumpHeight);
}

}
