#include "dm.hpp"
#include <array>
#include <set>

namespace x86 {

static uptr find(const char* text, int reg, bool after) {
    std::set<uptr> found;

    for (auto str : textStrings(text)) {
        for (const auto& ref : ripLeas()) {
            if (ref.target != str || ref.reg != reg)
                continue;

            std::array<uint8_t, 0x100> bytes{};
            auto start = after ? ref.address : ref.address - 0x20;

            if (!memory::read(start, bytes.data(), bytes.size()))
                continue;

            if (after) {
                for (size_t at = 0; at < bytes.size(); ++at) {
                    if (bytes[at] != 0xba)
                        continue;

                    Insn in;

                    if (!decode(bytes.data() + at, bytes.size() - at, in))
                        continue;

                    auto next = at + in.length;
                    Insn call;

                    if (in.imm == 1 && next < bytes.size() && decode(bytes.data() + next, bytes.size() - next, call) && call.isCall && call.opcode == 0xe8) {
                        auto fn = start + next + call.relTarget;

                        if (memory::inImage(fn))
                            found.insert(fn - memory::base());
                    }
                }
            } else {
                for (size_t at = 0; at + 9 <= 0x20; ++at) {
                    Insn call;

                    if (!decode(bytes.data() + at, bytes.size() - at, call) || !call.isCall || call.opcode != 0xe8)
                        continue;

                    auto next = at + call.length;
                    Insn jump;

                    if (bytes[next] != 0x84 || bytes[next + 1] != 0xc0 || !decode(bytes.data() + next + 2, bytes.size() - next - 2, jump) || !jump.isConditional)
                        continue;

                    auto fn = start + at + call.relTarget;

                    if (memory::inImage(fn))
                        found.insert(fn - memory::base());
                }
            }
        }
    }

    return dump::one({found.begin(), found.end()});
}

void tasks() {
    auto submit = find("[FLog::Error] [VideoDeviceInput::raiseWithDMWriteLock] Unable to raise property change due to no DataModel.", 2, true);
    auto check = find("DM Lock Violation", 7, false);
    dump::add("DataModel::SubmitTask", submit);
    dump::add("DataModel::HasWriteLock", check);
}

}
