#include "dm.hpp"
#include <cstring>
#include <algorithm>

namespace x86 {

void raycast() {
    std::vector<Raycast> casts;
    std::vector<Raycast> ignores;
    std::vector<Raycast> whitelist;
    auto base = memory::base();

    memory::cache(true);

    for (const auto& seg : memory::segments) {
        if (seg.name.rfind("__DATA", 0) != 0)
            continue;

        for (size_t at = 0; at < seg.size; at += 0x10000) {
            std::vector<uint8_t> bytes(std::min<size_t>(0x10000 + 8, seg.size - at));
            if (!memory::read(seg.start + at, bytes.data(), bytes.size()))
                continue;

            for (size_t i = 0; i < 0x10000 && i + 16 <= bytes.size(); i += 8) {
                uptr table;
                uptr name;
                std::memcpy(&table, bytes.data() + i, sizeof(table));
                std::memcpy(&name, bytes.data() + i + 8, sizeof(name));

                if (!memory::inImage(table) || !memory::valid(name))
                    continue;

                auto desc = seg.start + at + i;
                auto type = rtti::name(desc);
                if (type.find("BoundFuncDesc") == std::string::npos || type.find("WorldRoot") == std::string::npos)
                    continue;

                auto method = memory::readString(name);
                if (method != "Raycast" && method != "FindPartOnRayWithIgnoreList" && method != "FindPartOnRayWithWhitelist")
                    method = memory::rawString(name);

                if (method != "Raycast" && method != "FindPartOnRayWithIgnoreList" && method != "FindPartOnRayWithWhitelist")
                    continue;

                for (uptr off = 0x40; off < 0xb0; off += 8) {
                    auto function = memory::read<uptr>(desc + off);

                    for (const auto& textSeg : memory::segments) {
                        if (textSeg.name != "__TEXT" || function < textSeg.start || function - textSeg.start >= textSeg.size)
                            continue;

                        if (method == "Raycast")
                            casts.push_back({desc - base, off, function - base});
                        else if (method == "FindPartOnRayWithIgnoreList")
                            ignores.push_back({desc - base, off, function - base});
                        else
                            whitelist.push_back({desc - base, off, function - base});
                    }
                }
            }
        }
    }

    memory::cache(false);
    auto matching = casts;

    matching.erase(std::remove_if(matching.begin(), matching.end(), [&](const auto& cast) {
        return std::none_of(ignores.begin(), ignores.end(), [&](const auto& ignore) {
            return cast.offset == ignore.offset;
        });
    }), matching.end());

    casts = std::move(matching);
    ignores.erase(std::remove_if(ignores.begin(), ignores.end(), [&](const auto& ignore) {
        return std::none_of(casts.begin(), casts.end(), [&](const auto& cast) {
            return cast.offset == ignore.offset;
        });
    }), ignores.end());

    if (casts.size() != 1 || ignores.size() != 1)
        dump::couldntFind();

    std::erase_if(whitelist, [&](const auto& value) { return value.offset != casts[0].offset; });
    if (whitelist.size() != 1)
        dump::couldntFind();

    dump::add("WorldRoot::RaycastBoundDesc", casts[0].desc);
    dump::add("WorldRoot::FunctionPointerOffset", casts[0].offset);
    dump::add("WorldRoot::RaycastFn", casts[0].function);
    dump::add("WorldRoot::FindPartOnRayWithWhitelistBoundDesc", whitelist[0].desc);
    dump::add("WorldRoot::FindPartOnRayWithWhitelistFn", whitelist[0].function);
    dump::add("WorldRoot::FindPartOnRayWithIgnoreListBoundDesc", ignores[0].desc);
    dump::add("WorldRoot::FindPartOnRayWithIgnoreListFn", ignores[0].function);
}

}
