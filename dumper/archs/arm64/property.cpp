#include "dm.hpp"
#include <cstring>
#include <set>
#include <algorithm>

namespace arm64 {

static bool adrp(uint32_t op, uptr pc, unsigned reg, uptr& out) {
    if ((op & 0x9f00001f) != (0x90000000 | reg))
        return false;

    int64_t imm = ((op >> 29) & 3) | (((op >> 5) & 0x7ffff) << 2);
    if (imm & (1 << 20))
        imm -= 1 << 21;

    auto page = static_cast<intptr_t>(pc & ~uptr(0xfff));
    out = static_cast<uptr>(page + imm * 0x1000);
    return true;
}

static bool add(uint32_t op, unsigned reg, uptr page, uptr& out) {
    if ((op & 0xffc003ff) != (0x91000000 | (reg << 5) | reg))
        return false;

    out = page + ((op >> 10) & 0xfff);
    return true;
}

static uptr address(uptr at, unsigned reg) {
    for (uptr i = at; i < at + 0x40; i += 4) {
        uptr page;
        if (!adrp(memory::read<uint32_t>(i), i, reg, page))
            continue;

        for (uptr next = i + 4; next <= i + 16; next += 4) {
            uptr out;
            if (add(memory::read<uint32_t>(next), reg, page, out))
                return out;
        }
    }

    return 0;
}

static uptr field(uptr getter) {
    for (uptr at = getter; at < getter + 0x40; at += 4) {
        auto op = memory::read<uint32_t>(at);

        if ((op & 0xffc003e0) == 0xbd400000)
            return ((op >> 10) & 0xfff) * 4;
        if ((op & 0xffc003e0) == 0xb9400000)
            return ((op >> 10) & 0xfff) * 4;
        if ((op & 0xffc003e0) == 0x39400000)
            return (op >> 10) & 0xfff;
        if ((op & 0xffc003e0) == 0xf9400000)
            return ((op >> 10) & 0xfff) * 8;
        if ((op & 0xffc003e0) == 0xfd400000)
            return ((op >> 10) & 0xfff) * 8;
        if ((op & 0xffc003e0) == 0x91000000)
            return (op >> 10) & 0xfff;
    }

    return 0;
}

static uptr adjustment(uptr setter) {
    for (uptr at = setter; at < setter + 0xa0; at += 4) {
        auto op = memory::read<uint32_t>(at);
        if ((op & 0xffc003e0) == 0xd1000000)
            return (op >> 10) & 0xfff;
    }

    return 0;
}

std::vector<uptr> fields(const std::string& name, const std::string& owner, uptr object) {
    std::optional<intptr_t> base;
    if (object && !owner.empty()) {
        base = rtti::offset(object, owner + "Prop");
        if (!base)
            return {};
    }
    auto names = text::strings(name);
    if (names.empty())
        return {};

    std::set<uptr> found;

    for (const auto& seg : memory::segments) {
        if (seg.name != "__TEXT")
            continue;

        for (size_t at = 0; at < seg.size; at += 0x10000) {
            size_t size = std::min<size_t>(0x10000 + 0x20, seg.size - at);
            std::vector<uint8_t> data(size);
            if (!memory::read(seg.start + at, data.data(), data.size()))
                continue;

            for (size_t i = 0; i + 20 <= data.size(); i += 4) {
                uint32_t op;
                std::memcpy(&op, data.data() + i, sizeof(op));

                uptr page;
                if (!adrp(op, seg.start + at + i, 1, page))
                    continue;

                bool match = false;
                for (size_t next = i + 4; next <= i + 16; next += 4) {
                    uint32_t addOp;
                    std::memcpy(&addOp, data.data() + next, sizeof(addOp));
                    uptr value;
                    if (!add(addOp, 1, page, value))
                        continue;
                    if (std::find(names.begin(), names.end(), value) != names.end())
                        match = true;
                }
                if (!match)
                    continue;

                auto getter = address(seg.start + at + i, 3);
                auto setter = address(seg.start + at + i, 5);
                auto off = field(getter);
                if (off && base && *base >= 0 && off + *base < 0x8000)
                    found.insert(off + *base);
                else if (off && setter)
                    found.insert(off + adjustment(setter));
            }
        }
    }

    return {found.begin(), found.end()};
}

}
