#include "dm.hpp"
#include <set>

namespace arm64 {

static bool address(uptr at, unsigned reg, uptr& out) {
    auto op = memory::read<uint32_t>(at);
    auto next = memory::read<uint32_t>(at + 4);
    if ((op & 0x9f00001f) != (0x90000000 | reg) || (next & 0xffc003ff) != (0x91000000 | (reg << 5) | reg))
        return false;

    int64_t imm = ((op >> 29) & 3) | (((op >> 5) & 0x7ffff) << 2);
    if (imm & (1 << 20))
        imm -= 1 << 21;
    out = static_cast<uptr>(static_cast<intptr_t>(at & ~uptr(0xfff)) + imm * 0x1000) + ((next >> 10) & 0xfff);
    return true;
}

std::optional<uptr> loaded(uptr base) {
    std::set<uptr> found;
    for (auto name : text::strings("IsLoaded")) {
        for (auto ref : textReferences(name, 3, 1, true)) {
            if (!memory::inImage(ref - 8))
                continue;
            uptr decoded = 0, getter = 0;
            if (!address(ref, 3, decoded) || decoded != name || !address(ref - 8, 1, getter) || !memory::inImage(getter))
                continue;
            auto op = memory::read<uint32_t>(getter);
            auto off = (op >> 10) & 0xfff;
            if ((op & 0xffc003ff) == 0x39400000 && memory::read<uint32_t>(getter + 4) == 0xd65f03c0 && off && memory::read<uint8_t>(base + off) == 1)
                found.insert(off);
        }
    }

    if (found.size() != 1)
        return {};
    return *found.begin();
}

}
