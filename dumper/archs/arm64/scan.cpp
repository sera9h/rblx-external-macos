#include "dm.hpp"
#include <algorithm>
#include <cstring>
#include <set>

namespace arm64 {

std::vector<uptr> textReferences(uptr target, unsigned reg, unsigned steps, bool same) {
    std::set<uptr> found;
    steps = std::min(steps, 4u);

    for (const auto& seg : memory::segments) {
        if (seg.name != "__TEXT")
            continue;
        for (size_t at = 0; at < seg.size; at += 0x10000) {
            auto size = std::min<size_t>(0x10000 + steps * 4, seg.size - at);
            std::vector<uint32_t> words(size / 4);
            if (!memory::read(seg.start + at, words.data(), words.size() * 4))
                continue;

            for (size_t i = 0; i < 0x4000 && i + 1 < words.size(); ++i) {
                auto op = words[i];
                if ((op & 0x9f000000) != 0x90000000 || (reg < 32 && (op & 31) != reg))
                    continue;

                auto source = op & 31;
                int64_t pages = ((op >> 29) & 3) | (((op >> 5) & 0x7ffff) << 2);
                if (pages & (1 << 20))
                    pages -= 1 << 21;

                auto pc = seg.start + at + i * 4;
                auto page = (pc & ~uptr(0xfff)) + pages * 0x1000;
                for (size_t j = i + 1; j < words.size() && j <= i + steps; ++j) {
                    auto add = words[j];
                    if ((add & 0xffc003e0) == (0x91000000 | (source << 5)) && (!same || (add & 31) == source) && page + ((add >> 10) & 0xfff) == target)
                        found.insert(pc);
                }
            }
        }
    }

    return {found.begin(), found.end()};
}

}
