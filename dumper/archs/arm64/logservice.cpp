#include "dm.hpp"

namespace arm64 {

void log() {
    const char message[] = "CGAssociateMouseAndMouseCursorPosition() failed, error code is %i"; // yes i'm using a error message to find the func addr
    std::vector<uptr> found;
    auto base = memory::base();

    auto string = dump::one(text::strings(message));
    auto refs = textReferences(string, 1, 1, true);
    for (const auto& seg : memory::segments) {
        if (seg.name != "__TEXT")
            continue;
        for (auto pc : refs) {
            if (pc < seg.start || pc - seg.start + 16 > seg.size)
                continue;
            auto add = memory::read<uint32_t>(pc + 4);
            auto move = memory::read<uint32_t>(pc + 8);
            auto call = memory::read<uint32_t>(pc + 12);
            if ((add & 0xffc003ff) != 0x91000021 || move != 0x52800060 || (call & 0xfc000000) != 0x94000000)
                continue;
            int64_t offset = call & 0x3ffffff;
            if (offset & (1 << 25))
                offset -= 1 << 26;
            auto function = pc + 12 + offset * 4;
            if (function >= seg.start && function - seg.start < seg.size)
                found.push_back(function - base);
        }
    }

    dump::add("LogService::Print", dump::one(found));
}

}
