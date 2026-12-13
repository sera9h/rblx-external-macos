#include "dm.hpp"
#include <algorithm>
#include <set>

namespace x86 {

uptr friendCache() {
    auto text = dump::one(textStrings("[DFLog::FriendServiceCache] FriendService: CacheStatusOnline (%lld %lld) %s"));
    auto ref = dump::one(textReferences(text));
    std::array<uint8_t, 0x100> code{};
    if (!memory::read(ref, code.data(), code.size()))
        dump::couldntFind();

    std::set<uptr> found;
    for (size_t at = 0; at < code.size(); ++at) {
        Insn lea;
        if (!decode(code.data() + at, code.size() - at, lea) || lea.opcode != 0x8d || !lea.mem || lea.rip || lea.reg != REG_RDI || lea.base == 4 || lea.base == 5 || lea.disp <= 0 || lea.disp >= 0x400)
            continue;

        auto end = std::min(code.size(), at + 0x30);
        bool call = false;
        for (size_t next = at + lea.length; next < end; ++next) {
            Insn in;
            if (!decode(code.data() + next, code.size() - next, in))
                continue;
            if (in.isCall)
                call = true;
            if (call && in.opcode == 0x8b && in.mem && in.base == 0 && in.disp == offsetof(friendservice::Node, status)) {
                found.insert(static_cast<uptr>(lea.disp));
                break;
            }
        }
    }

    return dump::one(std::vector<uptr>(found.begin(), found.end()));
}

}
