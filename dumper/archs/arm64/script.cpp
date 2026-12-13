#include "dm.hpp"
#include <vector>

namespace arm64 {

static uptr bl(uint32_t op, uptr pc) {
    if ((op & 0xfc000000) != 0x94000000)
        return 0;
    int64_t imm = op & 0x3ffffff;
    if (imm & (1 << 25))
        imm -= 1 << 26;
    return pc + imm * 4;
}

static uptr b(uint32_t op, uptr pc) {
    if ((op & 0xfc000000) != 0x14000000)
        return 0;
    int64_t imm = op & 0x3ffffff;
    if (imm & (1 << 25))
        imm -= 1 << 26;
    return pc + imm * 4;
}

static uint32_t insn(uptr at) {
    return memory::read<uint32_t>(at);
}

static uptr ldrbImm(uptr at) {
    auto op = insn(at);
    if ((op & 0xffc003e0) != 0x39400000)
        return 0;
    if (insn(at + 4) != 0xd65f03c0)
        return 0;
    return (op >> 10) & 0xfff;
}

static uptr addImmX0(uptr at, size_t size) {
    std::vector<uptr> found;
    for (size_t i = 0; i + 4 <= size; i += 4) {
        auto op = insn(at + i);
        if ((op & 0xffc003ff) != 0x91000000)
            continue;
        found.push_back((op >> 10) & 0xfff);
    }
    return dump::one(found);
}

static uptr stub(uptr at) {
    auto facet = bl(insn(at + 8), at + 8);
    auto loader = b(insn(at + 16), at + 16);
    if (!facet || !loader)
        return 0;
    if (insn(at) != 0xa9bf7bfd)
        return 0;

    auto field = ldrbImm(loader);
    if (!field)
        return 0;
    return addImmX0(facet, 0x40) + field;
}

uptr requireBypass() {
    auto string = dump::one(text::strings("Cannot require a RobloxScript module from a non RobloxScript context"));
    auto refs = textReferences(string, 32, 1);
    if (refs.empty())
        dump::couldntFind();

    std::vector<uptr> found;
    for (auto ref : refs) {
        auto start = ref > 0x900 ? ref - 0x900 : ref;
        for (uptr at = start; at + 4 <= ref; at += 4) {
            auto target = bl(insn(at), at);
            if (!target || !memory::inImage(target))
                continue;
            auto off = stub(target);
            if (off)
                found.push_back(off);
        }
    }
    return dump::one(found);
}

}
