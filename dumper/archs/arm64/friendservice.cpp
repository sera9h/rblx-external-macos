#include "dm.hpp"
#include <map>

namespace arm64 {

uptr friendCache() {
    auto message = dump::one(text::strings("[DFLog::FriendServiceCache] FriendService: CacheStatusOnline (%lld %lld) %s"));
    auto ref = dump::one(textReferences(message, 32, 1, true));
    std::map<uptr, int> found;
    for (uptr at = ref; at < ref + 0x80; at += 4) {
        auto op = memory::read<uint32_t>(at);
        if ((op & 0xffc0001f) != 0x91000000)
            continue;
        auto offset = (op >> 10) & 0xfff;
        auto call = memory::read<uint32_t>(at + 8);
        auto branch = memory::read<uint32_t>(at + 12);
        auto load = memory::read<uint32_t>(at + 16);
        if (offset && offset < 0x400 && (call & 0xfc000000) == 0x94000000 && (branch & 0xff00001f) == 0xb4000000 && (load & 0xffc003e0) == 0xb9400000 && ((load >> 10) & 0xfff) * 4 == offsetof(friendservice::Node, status))
            ++found[offset];
    }

    std::vector<uptr> offsets;
    for (auto [offset, count] : found) {
        if (count >= 2)
            offsets.push_back(offset);
    }

    return dump::one(offsets);
}

}
