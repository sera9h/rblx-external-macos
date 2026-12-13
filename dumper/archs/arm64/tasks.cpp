#include "dm.hpp"
#include <set>

namespace arm64 {

static uptr branch(uint32_t op, uptr pc) {
    if ((op & 0xfc000000) != 0x94000000)
        return 0;

    int64_t value = op & 0x3ffffff;

    if (value & (1 << 25))
        value -= 1 << 26;

    return pc + value * 4;
}

static uptr find(const char* message, unsigned reg, bool after) {
    std::set<uptr> found;

    for (auto string : text::strings(message)) {
        for (auto pc : textReferences(string, reg, 4, true)) {
            if (after) {
                for (uptr j = 8; j < 0xa0; j += 4) {
                    if (memory::read<uint32_t>(pc + j) != 0x52800022)
                        continue;

                    auto fn = branch(memory::read<uint32_t>(pc + j + 4), pc + j + 4);

                    if (memory::inImage(fn))
                        found.insert(fn - memory::base());
                }
            } else {
                for (uptr j = 4; j <= 0x20; j += 4) {
                    auto fn = branch(memory::read<uint32_t>(pc - j), pc - j);

                    if (memory::inImage(fn)) {
                        found.insert(fn - memory::base());
                        break;
                    }
                }
            }
        }
    }

    return dump::one({found.begin(), found.end()});
}

void tasks() {
    auto submit = find("[FLog::Error] [VideoDeviceInput::raiseWithDMWriteLock] Unable to raise property change due to no DataModel.", 2, true);
    auto check = find("DM Lock Violation", 0, false);
    dump::add("DataModel::SubmitTask", submit);
    dump::add("DataModel::HasWriteLock", check);
}

}
