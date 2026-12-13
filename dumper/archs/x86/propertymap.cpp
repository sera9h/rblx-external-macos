#include "dm.hpp"
#include <algorithm>

namespace x86::propertymap {

using ::propertymap::Layout;
using ::propertymap::add;
using ::propertymap::plsValid;
using ::propertymap::Instruction;

static std::vector<Instruction> code(uptr start, size_t limit) {
    for (const auto& seg : memory::segments) {
        if (seg.name != "__TEXT" || start < seg.start || start - seg.start >= seg.size)
            continue;

        std::vector<uint8_t> bytes(std::min(limit, seg.size - (start - seg.start)));
        if (!memory::read(start, bytes.data(), bytes.size()))
            return {};

        std::vector<Instruction> out;

        for (size_t at = 0; at < bytes.size();) {
            x86::Insn in;
            if (!x86::decode(bytes.data() + at, bytes.size() - at, in) || in.isTrap)
                return {};

            out.push_back({start + at, in});
            if (in.isRet)
                return out;

            at += in.length;
        }

        return {};
    }

    return {};
}

static bool operand(const x86::Insn& in) {
    return in.mem && !in.rip && !in.sib && in.disp >= 0;
}

static bool equal(const x86::Insn& in) {
    return in.isConditional && in.opcode == (in.twoByte ? 0x84 : 0x74);
}

static bool shl(const x86::Insn& in, unsigned& shift, uint8_t& reg) {
    if (in.twoByte || in.opcode != 0xc1 || !in.rexW || in.mod != 3 || (in.reg & 7) != 4 || in.imm < 3 || in.imm > 6)
        return false;

    shift = static_cast<unsigned>(in.imm);
    reg = in.modrmRm;

    return true;
}

static bool lookup(uptr fn, Layout& layout, uptr& mapFn) {
    auto insns = code(fn, 0x100);

    for (size_t i = 0; i < insns.size(); ++i) {
        const auto& adjust = insns[i].in;
        if (adjust.twoByte || !adjust.rexW || (adjust.opcode != 0x81 && adjust.opcode != 0x83) || adjust.mod != 3 || adjust.modrmRm != x86::REG_RDI || (adjust.reg & 7) != 0)
            continue;

        int64_t offset = adjust.opcode == 0x83 ? static_cast<int8_t>(adjust.imm)
                                                 : static_cast<int32_t>(adjust.imm);
        if (offset <= 0 || offset >= 0x8000)
            continue;

        for (size_t j = i + 1; j < std::min(insns.size(), i + 5); ++j) {
            if (!insns[j].in.isCall)
                continue;

            for (size_t k = j + 1; k + 1 < std::min(insns.size(), j + 8); ++k) {
                const auto& state = insns[k].in;
                const auto& branch = insns[k + 1];

                if (state.twoByte || state.opcode != 0x83 || (state.reg & 7) != 7 || state.rexW || state.operand16 || !operand(state) || state.base != 0 || state.imm != 0 || !equal(branch.in))
                    continue;

                auto target = branch.address + branch.in.relTarget;
                auto entry = std::find_if(insns.begin(), insns.end(), [&](const Instruction& in) {
                    return in.address == target;
                });

                if (entry == insns.end() || entry->in.twoByte || entry->in.opcode != 0x8b || !entry->in.rexW || !operand(entry->in) || entry->in.reg != 0 || entry->in.base != 0 || entry->in.disp != 0)
                    continue;

                layout.propertyMap = static_cast<uptr>(offset);
                layout.entryState = static_cast<uptr>(state.disp);
                mapFn = insns[j].address + insns[j].in.relTarget;

                return state.disp > 0;
            }
        }
    }

    return false;
}

static bool map(uptr fn, Layout& layout, uptr& hashFn) {
    auto insns = code(fn, 0x100);

    for (size_t i = 0; i + 3 < insns.size(); ++i) {
        const auto& mask = insns[i].in;
        const auto& bucket = insns[i + 1].in;
        const auto& entries = insns[i + 3].in;
        unsigned shift;
        uint8_t reg;

        if (mask.twoByte || mask.opcode != 0x8b || mask.rexW || mask.operand16 || !operand(mask) || bucket.twoByte || bucket.opcode != 0x23 || bucket.rexW || !bucket.mem || !bucket.sib || bucket.reg != mask.reg || !shl(insns[i + 2].in, shift, reg) || reg != mask.reg || entries.twoByte || entries.opcode != 0x03 || !entries.rexW || !operand(entries) || entries.reg != reg || entries.base != mask.base)
            continue;

        layout.entries = static_cast<uptr>(entries.disp);
        layout.entrySize = uptr(1) << shift;
        layout.mask = static_cast<uptr>(mask.disp);

        for (size_t j = 0; j < i; ++j) {
            if (insns[j].in.isCall) {
                hashFn = insns[j].address + insns[j].in.relTarget;

                return layout.entryState + 4 <= layout.entrySize;
            }
        }
    }

    return false;
}

static bool name(uptr fn, const Layout& layout, uptr& name) {
    auto insns = code(fn, 0x400);

    for (size_t i = 0; i + 3 < insns.size(); ++i) {
        unsigned shift;
        uint8_t reg;
        const auto& entries = insns[i + 1].in;
        const auto& arg = insns[i + 2].in;
        const auto& call = insns[i + 3];

        if (!shl(insns[i].in, shift, reg) || (uptr(1) << shift) != layout.entrySize || entries.twoByte || entries.opcode != 0x03 || !entries.rexW || !operand(entries) || entries.reg != reg || entries.disp != static_cast<int64_t>(layout.entries) || arg.twoByte || arg.opcode != 0x89 || !arg.rexW || arg.mod != 3 || arg.reg != reg || arg.modrmRm != x86::REG_RSI || !call.in.isCall)
            continue;

        auto helper = code(call.address + call.in.relTarget, 0x100);
        for (size_t j = 0; j + 1 < helper.size(); ++j) {
            const auto& prop = helper[j].in;
            const auto& field = helper[j + 1].in;

            if (!prop.twoByte && prop.opcode == 0x8b && prop.rexW && operand(prop) && prop.base == x86::REG_RSI && prop.disp == 0 && !field.twoByte && field.opcode == 0x8b && field.rexW && operand(field) && field.base == prop.reg && field.disp < 0x100) {
                name = static_cast<uptr>(field.disp);

                return true;
            }
        }
    }

    return false;
}

static bool returned(const uint8_t* bytes, size_t size, size_t at, size_t flag) {
    for (size_t i = at; i < flag;) {
        x86::Insn in;
        if (!x86::decode(bytes + i, size - i, in) || i + in.length > flag || in.isCall || in.isJmp || in.isRet || in.isTrap || (!in.isConditional && x86::writes(in, 0)))
            return false;

        i += in.length;
    }

    return true;
}

void scan() {
    memory::cache(true);
    std::vector<Layout> found;

    for (auto string : x86::textStrings("%s is not a scriptable property.")) {
        for (auto ref : x86::textReferences(string)) {
            std::vector<uint8_t> bytes(0x1000);
            if (!memory::read(ref - bytes.size(), bytes.data(), bytes.size()))
                continue;

            auto start = ref - bytes.size();

            for (size_t i = 0; i < bytes.size(); ++i) {
                x86::Insn flag;
                if (!x86::decode(bytes.data() + i, bytes.size() - i, flag) || flag.twoByte || flag.opcode != 0xf6 || (flag.reg & 7) != 0 || !operand(flag) || flag.base != 0 || flag.disp > 0x1000 || !flag.imm || (flag.imm & (flag.imm - 1)))
                    continue;

                auto branchAt = i + flag.length;
                x86::Insn branch;
                if (!x86::decode(bytes.data() + branchAt, bytes.size() - branchAt, branch) || !equal(branch))
                    continue;

                auto target = start + branchAt + branch.relTarget;
                if (target > ref || ref - target > 0x40)
                    continue;

                for (size_t j = i; j > 0 && i - j < 0x30; --j) {
                    auto at = j - 1;
                    x86::Insn call;
                    if (bytes[at] != 0xe8 || !x86::decode(bytes.data() + at, bytes.size() - at, call) || !call.isCall || at + call.length > i || !returned(bytes.data(), bytes.size(), at + call.length, i))
                        continue;

                    Layout layout;
                    layout.scriptable = static_cast<uptr>(flag.disp);
                    layout.scriptableBit = static_cast<uptr>(flag.imm);
                    uptr mapFn = 0;
                    uptr hashFn = 0;

                    if (lookup(start + at + call.relTarget, layout, mapFn) && map(mapFn, layout, hashFn) && name(hashFn, layout, layout.name) && plsValid(dump::game, layout) && plsValid(instance::findFirstChild(dump::game, "Workspace"), layout) && std::find(found.begin(), found.end(), layout) == found.end())
                        found.push_back(layout);
                }
            }
        }
    }

    memory::cache(false);
    if (found.size() != 1)
        dump::couldntFind();

    add(found.front());
}

}
