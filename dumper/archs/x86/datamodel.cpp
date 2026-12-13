#include "dm.hpp"
#include <algorithm>
#include <set>

namespace x86 {

std::optional<uptr> loaded(uptr base) {
    auto names = textStrings("IsLoaded");
    std::set<uptr> found;

    for (const auto& ref : ripLeas()) {
        if (std::find(names.begin(), names.end(), ref.target) == names.end())
            continue;

        std::array<uint8_t, 7> bytes{};
        Insn lea;
        if (!memory::read(ref.address - bytes.size(), bytes.data(), bytes.size()) || !decode(bytes.data(), bytes.size(), lea) || !lea.rip || lea.length != bytes.size())
            continue;

        uptr getter = 0;
        if (ref.reg == 1 && lea.reg == REG_RSI) {
            getter = ref.address + lea.disp;
        } else if (ref.reg == 2 && lea.reg == REG_RDI && rtti::name(ref.address + lea.disp).find("BoundFuncDesc<RBX::DataModel,") != std::string::npos) {
            std::array<uint8_t, 64> code{};
            if (!memory::read(ref.address, code.data(), code.size()))
                continue;

            for (size_t at = 0; at < code.size();) {
                Insn in;
                if (!decode(code.data() + at, code.size() - at, in) || !in.length)
                    break;
                if (!in.twoByte && in.opcode == 0x8d && in.rip && in.rexW && in.reg == 0) {
                    getter = ref.address + at + in.length + in.disp;
                    break;
                }
                at += in.length;
            }
        }

        std::array<uint8_t, 32> code{};
        if (!memory::inImage(getter) || !memory::read(getter, code.data(), code.size()))
            continue;

        for (size_t at = 0; at < code.size();) {
            Insn in;
            if (!decode(code.data() + at, code.size() - at, in) || !in.length)
                break;
            if (!in.twoByte && in.opcode == 0x8a && in.mem && in.base == REG_RDI && in.reg == 0 && in.disp > 0 && in.disp < 0x1000 && memory::read<uint8_t>(base + in.disp) == 1)
                found.insert(in.disp);
            if (in.isRet || in.isCall || in.isJmp)
                break;
            at += in.length;
        }
    }

    if (found.size() != 1)
        return {};
    return *found.begin();
}

}
