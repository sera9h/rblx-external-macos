#include "dm.hpp"
#include <algorithm>
#include <map>
#include <vector>
#include <set>

namespace arm64 {

uptr rendererAlpha(uptr table, uptr queue, std::array<uptr, 2>& materials) {
    std::vector<uptr> found;

    for (auto ref : textReferences(table, 32, 4, true)) {
        auto store = memory::read<uint32_t>(ref + 12);
        auto byte = memory::read<uint32_t>(ref + 16);
        auto next = memory::read<uint32_t>(ref + 20);

        if (memory::read<uint32_t>(ref + 8) != 0xa9000408 || (store & 0xffc003ff) != 0xb9000005 || ((store >> 10) & 0xfff) * 4 != queue || (byte & 0xffc003ff) != 0x39000006 || (next & 0xffc003ff) != 0xb9000007)
            continue;

        auto material = memory::read<uint32_t>(ref + 28);
        auto decal = memory::read<uint32_t>(ref + 56);

        if (memory::read<uint32_t>(ref + 24) != 0x3dc00040 || (material & 0xffc003ff) != 0x3d800000 || memory::read<uint32_t>(ref + 52) != 0x3dc00060 || (decal & 0xffe00fff) != 0x3c800000)
            continue;

        materials = {((material >> 10) & 0xfff) * 16, (decal >> 12) & 0x1ff};
        found.push_back((byte >> 10) & 0xfff);
    }
    return dump::one(found);
}

uptr rendererMesh(uptr table) {
    auto bind = memory::read<uptr>(table + 0x18);
    std::set<uptr> found;

    for (uptr at = bind - 0x1000; at < bind + 0x1000; at += 4) {
        auto op = memory::read<uint32_t>(at);
        if ((op & 0xffc003ff) != 0xb9400001 || memory::read<uint32_t>(at + 4) != 0x12001c28 || memory::read<uint32_t>(at + 8) != 0x1e230100 || memory::read<uint32_t>(at + 12) != 0x52a86fe8 || memory::read<uint32_t>(at + 16) != 0x1e270101)
            continue;
        found.insert(((op >> 10) & 0xfff) * 4);
    }
    return dump::one({found.begin(), found.end()});
}

renderer::Layout rendererLayout(uptr table, uptr binding) {
    auto fn = memory::read<uptr>(table + 0x38);
    std::vector<renderer::Layout> found;

    for (uptr at = fn; at < fn + 0x300; at += 4) {
        auto a = memory::read<uint32_t>(at);
        auto b = memory::read<uint32_t>(at + 4);
        auto c = memory::read<uint32_t>(at + 8);

        if ((a & 0xffc003ff) != 0xf9400013 || (b & 0xffc003ff) != 0xf9400008 || (c & 0xffc003ff) != 0xf9400100)
            continue;

        if ((memory::read<uint32_t>(at + 12) & 0xfc000000) != 0x94000000 || memory::read<uint32_t>(at + 16) != 0xaa0003e3 || memory::read<uint32_t>(at + 20) != 0xaa1303e0 || memory::read<uint32_t>(at + 24) != 0x52800001 || memory::read<uint32_t>(at + 28) != 0x52800002)
            continue;

        auto call = memory::read<uint32_t>(at + 32);
        if ((call & 0xfc000000) != 0x94000000)
            continue;

        int64_t disp = call & 0x03ffffff;
        if (disp & 0x02000000)
            disp -= 0x04000000;

        auto helper = static_cast<uptr>(static_cast<int64_t>(at + 32) + disp * 4);
        auto first = memory::read<uint32_t>(helper + 4);
        auto last = memory::read<uint32_t>(helper + 8);
        auto step = memory::read<uint32_t>(helper + 56);

        if ((first & 0xffc003ff) != 0xf9400000 || (last & 0xffc003ff) != 0xf9400108 || (step & 0xffc003ff) != 0x91000000)
            continue;

        renderer::Layout layout{};
        layout.technique = ((a >> 10) & 0xfff) * 8;
        layout.begin = ((first >> 10) & 0xfff) * 8;
        layout.end = ((last >> 10) & 0xfff) * 8;
        layout.stride = (step >> 10) & 0xfff;

        auto same = [&](const auto& value) { return value.technique == layout.technique && value.begin == layout.begin && value.end == layout.end && value.stride == layout.stride; };
        if (std::none_of(found.begin(), found.end(), same))
            found.push_back(layout);
    }
    if (found.size() != 1)
        dump::couldntFind();

    auto render = memory::read<uptr>(table + 0x30);
    std::map<uptr, size_t> loads;
    for (uptr at = render; at < render + 0x700; at += 4) {
        auto op = memory::read<uint32_t>(at);
        if ((op & 0xffc003e0) == 0xb9400280)
            ++loads[((op >> 10) & 0xfff) * 4];
    }

    size_t best = 0;
    bool tied = false;
    for (auto [off, count] : loads) {
        if (count > best) {
            found.front().queue = off;
            best = count;
            tied = false;
        } else if (count == best) {
            tied = true;
        }
    }
    if (best < 3 || tied)
        dump::couldntFind();

    auto first = memory::read<uint32_t>(fn + 0x10);
    auto second = memory::read<uint32_t>(fn + 0x14);
    auto third = memory::read<uint32_t>(fn + 0x18);
    if ((first & 0xffc003ff) != 0xf9400009 || (second & 0xffc003ff) != 0xf940000a || third != 0xb940014a)
        dump::couldntFind();
    found.front().context = ((first >> 10) & 0xfff) * 8;
    found.front().indices = ((second >> 10) & 0xfff) * 8;

    auto box = memory::read<uptr>(table + 0x40);
    auto zmax = memory::read<uint32_t>(box);
    auto zmin = memory::read<uint32_t>(box + 4);
    auto xmax = memory::read<uint32_t>(box + 12);
    auto xmin = memory::read<uint32_t>(box + 16);
    if ((zmax & 0xffc003ff) != 0xbd400000 || (zmin & 0xffc003ff) != 0xbd400001 || (xmax & 0xffe00fff) != 0xfc400001 || (xmin & 0xffc003ff) != 0xfd400002)
        dump::couldntFind();
    found.front().maxZ = ((zmax >> 10) & 0xfff) * 4;
    found.front().minZ = ((zmin >> 10) & 0xfff) * 4;
    found.front().maxX = (xmax >> 12) & 0x1ff;
    found.front().minX = ((xmin >> 10) & 0xfff) * 8;

    auto bind = memory::read<uptr>(table + 0x18);
    std::map<uptr, size_t> slots;
    for (uptr at = bind; at < bind + 0x200; at += 4) {
        auto op = memory::read<uint32_t>(at);
        if ((op & 0xffc003ff) == 0xb94002c1)
            ++slots[((op >> 10) & 0xfff) * 4];
    }

    std::vector<uptr> keys;
    for (auto [off, count] : slots)
        if (count >= 2)
            keys.push_back(off);
    found.front().slot = dump::one(keys);

    std::vector<std::array<uptr, 2>> states;
    for (uptr at = bind; at < bind + 0x300; at += 4) {
        auto a = memory::read<uint32_t>(at);
        auto b = memory::read<uint32_t>(at + 4);

        if ((a & 0xffc003ff) != 0x91000101 || (b & 0xffc003ff) != 0x91000102 || memory::read<uint32_t>(at + 12) != 0xaa1503e0 || memory::read<uint32_t>(at + 16) != 0xd63f0120)
            continue;
        std::array<uptr, 2> state{(a >> 10) & 0xfff, (b >> 10) & 0xfff};
        if (std::find(states.begin(), states.end(), state) == states.end())
            states.push_back(state);
    }
    if (states.size() != 1 || states[0][1] != states[0][0] + 12)
        dump::couldntFind();
    found.front().raster = states[0][0];
    found.front().blend = states[0][1];

    auto change = memory::read<uptr>(binding + 0x38);
    auto owner = memory::read<uint32_t>(change);
    auto flag = memory::read<uint32_t>(change + 4);
    if ((owner & 0xffc003ff) != 0xf9400003 || (flag & 0xffc003e0) != 0x39400060)
        dump::couldntFind();
    found.front().owner = ((owner >> 10) & 0xfff) * 8;
    return found.front();
}

}
