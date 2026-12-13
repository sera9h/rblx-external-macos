#include "dm.hpp"
#include <cstring>
#include <algorithm>
#include <set>

namespace fastflags {

using uptr = uintptr_t;

static uptr find(const char* name) {
    auto names = text::strings(name);
    std::set<uptr> found;
    for (const auto& seg : memory::segments) {
        if (seg.name != "__DATA_CONST" && seg.name != "__DATA")
            continue;
        for (size_t off = 0; off < seg.size; off += 0x10000) {
            auto size = std::min<size_t>(0x10000 + 16, seg.size - off);
            std::vector<uint8_t> data(size);
            if (!memory::read(seg.start + off, data.data(), size))
                continue;
            for (size_t i = 0; i + 24 <= size && i < 0x10000; i += 8) {
                uptr str = 0, ptr = 0;
                std::memcpy(&str, data.data() + i, 8);
                if (std::find(names.begin(), names.end(), str) == names.end())
                    continue;
                std::memcpy(&ptr, data.data() + i + 16, 8);
                auto segment = std::find_if(memory::segments.begin(), memory::segments.end(), [&](const auto& s) { return s.name == "__DATA" && ptr >= s.start && ptr - s.start < s.size; });
                if (segment != memory::segments.end() && memory::read<uptr>(ptr + 8) == str)
                    found.insert(ptr);
            }
        }
    }
    if (found.size() != 1)
        dump::couldntFind();
    return *found.begin() - memory::base();
}

void scan() {
    auto rate = find("S2PhysicsSenderRate");
    auto bandwidth = find("PhysicsSenderMaxBandwidthBps");
    if (rate)
        dump::add("FastFlags::S2PhysicsSenderRate", rate);
    if (bandwidth)
        dump::add("FastFlags::PhysicsSenderMaxBandwidthBps", bandwidth);
}

}
