#include "dm.hpp"

namespace chams {

void ghost(uintptr_t layer, uint32_t param) {
    memory::write<uint8_t>(layer + Offsets::MaterialLayer::FillModeByte, 0);
    memory::write<uint32_t>(layer + Offsets::MaterialLayer::MatFlags, 0);
    memory::write<uint32_t>(layer + Offsets::MaterialLayer::Param, param);
    memory::write<uint32_t>(layer + Offsets::MaterialLayer::Flags2, 0);
}

}
