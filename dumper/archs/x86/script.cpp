#include "dm.hpp"
#include <cstring>
#include <algorithm>
#include <vector>

namespace x86 {

static bool decode(const uint8_t* buf, size_t size, size_t off, x86::Insn& out) {
    if (off >= size)
        return false;
    return x86::decode(buf + off, size - off, out);
}

static bool loaderFeet(uptr loader, uptr& out) {
    uint8_t buf[0x20];
    if (!memory::read(loader, buf, sizeof(buf)))
        return false;

    size_t off = 0;
    uptr disp = 0;
    bool loaded = false;

    for (int step = 0; step < 8; step++) {
        x86::Insn in;
        if (!decode(buf, sizeof(buf), off, in))
            return false;
        if (in.isRet || in.isCall || in.isJmp || in.isConditional || in.isTrap || (!in.twoByte && in.opcode == 0xff))
            return false;

        if (in.mem && !in.rip && !in.sib && in.base == x86::REG_RDI) {
            bool byteLoad = (!in.twoByte && in.opcode == 0x8a) ||
                            (in.twoByte && (in.opcode == 0xb6 || in.opcode == 0xbe));
            if (byteLoad) {
                if (in.disp < 0 || in.disp >= 0x8000)
                    return false;
                disp = static_cast<uptr>(in.disp);
                loaded = true;
                off += in.length;
                break;
            }
        }

        if (x86::writes(in, x86::REG_RDI))
            return false;
        off += in.length;
    }

    if (!loaded)
        return false;

    for (int step = 0; step < 4; step++) {
        x86::Insn in;
        if (!decode(buf, sizeof(buf), off, in))
            return false;
        if (in.isRet) {
            out = disp;
            return true;
        }
        if (in.isCall || in.isJmp || in.isConditional || in.isTrap || (!in.twoByte && in.opcode == 0xff))
            return false;
        off += in.length;
    }
    return false;
}

static bool facetConst(uptr facet, uptr& out) {
    uint8_t buf[0x50];
    if (!memory::read(facet, buf, sizeof(buf)))
        return false;

    return x86::facet(buf, sizeof(buf), out);
}

static uptr stub(uptr at) {
    uint8_t buf[0x30];
    if (!memory::read(at, buf, sizeof(buf)))
        return 0;

    size_t off = 0;
    uptr facet = 0;
    uptr loader = 0;
    int calls = 0;

    for (int step = 0; step < 12; step++) {
        x86::Insn in;
        if (!decode(buf, sizeof(buf), off, in))
            return 0;

        if (in.isConditional || in.isTrap || (!in.twoByte && in.opcode == 0xff))
            return 0;

        if (in.isCall) {
            facet = at + off + in.relTarget;
            calls++;
        } else if (in.isJmp) {
            loader = at + off + in.relTarget;
            break;
        } else if (in.isRet) {
            return 0;
        }

        off += in.length;
    }

    if (calls != 1 || !loader)
        return 0;
    if (!memory::inImage(facet) || !memory::inImage(loader))
        return 0;

    uptr field = 0;
    uptr base = 0;
    if (!loaderFeet(loader, field) || !facetConst(facet, base))
        return 0;
    return base + field;
}

uptr requireBypass() {
    auto text = dump::one(x86::textStrings("Cannot require a RobloxScript module from a non RobloxScript context"));
    auto refs = x86::textReferences(text);
    if (refs.empty())
        dump::couldntFind();

    std::vector<uptr> found;
    for (auto ref : refs) {
        auto start = ref > 0x900 ? ref - 0x900 : ref;
        auto window = ref - start;
        std::vector<uint8_t> bytes(window + 5);
        if (!memory::read(start, bytes.data(), bytes.size()))
            continue;

        for (size_t i = 0; i + 5 <= bytes.size() && i < window; i++) {
            if (bytes[i] != 0xe8)
                continue;

            int32_t rel;
            std::memcpy(&rel, bytes.data() + i + 1, sizeof(rel));
            auto target = static_cast<uptr>(static_cast<intptr_t>(start + i + 5) + rel);
            if (!memory::inImage(target))
                continue;

            auto off = stub(target);
            if (off && std::find(found.begin(), found.end(), off) == found.end())
                found.push_back(off);
        }
    }
    return dump::one(found);
}

}
