#include "dm.hpp"
#include <charconv>
#include <regex>

namespace datamodel {

using uptr = uintptr_t;

static std::string fixture(uptr workspace, const std::string& name) {
    auto folder = instance::findFirstChild(workspace, name);
    auto children = instance::children(folder);
    return instance::name(dump::one(children));
}

static int number(const std::string& text) {
    int value = 0;
    auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size() || value < 0)
        dump::couldntFind();
    return value;
}

static uptr field(const std::string& name, uptr base) {
    auto off = dump::one(arch::fields(name, "DataModel", dump::game));
    if (dump::game < base || off > 0x1000 || dump::game - base > 0x1000 - off)
        dump::couldntFind();
    return dump::game - base + off;
}

static std::array<uptr, 3> view() {
    std::vector<std::array<uptr, 3>> found;
    uptr target = 0;

    for (uptr i = 0x100; i < 0x250; i += sizeof(uptr)) {
        auto first = memory::read<uptr>(dump::game + i);
        if (!memory::valid(first))
            continue;

        for (uptr j = 0; j < 0x50; j += sizeof(uptr)) {
            auto second = memory::read<uptr>(first + j);
            if (!memory::valid(second))
                continue;

            for (uptr k = 0; k < 0x50; k += sizeof(uptr)) {
                auto third = memory::read<uptr>(second + k);
                if (rtti::name(third) == "RBX::Graphics::RenderView") {
                    if (target && target != third)
                        dump::couldntFind();
                    target = third;
                    found.push_back({i, j, k});
                }
            }
        }
    }

    if (found.empty())
        dump::couldntFind();

    dump::view = target;
    return found.front();
}

static uptr server(uptr base) {
    const std::regex pattern(R"(^((25[0-5]|2[0-4]\d|1\d\d|\d\d|\d)\.){3}(25[0-5]|2[0-4]\d|1\d\d|\d\d|\d)\|(\d{1,5})$)");
    std::vector<uptr> found;

    for (uptr off = 0; off < 0x1000; off += sizeof(uptr)) {
        if (std::regex_match(memory::readString(base + off), pattern))
            found.push_back(off);
    }

    return dump::one(found);
}

void scan() {
    auto base = rtti::complete(dump::game);
    if (!memory::valid(base) || base > dump::game || dump::game - base > 0x1000)
        dump::couldntFind();

    auto workspace = services::WorkspaceService();
    auto job = fixture(workspace, "GetAJob");
    auto version = number(fixture(workspace, "PlaceVersion"));
    auto count = number(fixture(workspace, "AllPrimCount"));

    auto instanceOffset = dump::game - base;
    auto placeId = field("PlaceId", base);
    auto gameId = field("GameId", base);
    auto creatorId = field("CreatorId", base);

    auto loaded = arch::loaded(base);
    if (!loaded)
        dump::couldntFind();

    auto place = field("PlaceVersion", base);
    if (memory::read<int>(base + place) != version)
        dump::couldntFind();

    auto jobId = dump::string(base, job);
    std::vector<uptr> workspaces;
    for (auto off : dump::matches(base, &workspace, sizeof(workspace), 0x1000, sizeof(uptr))) {
        if (off < *loaded)
            workspaces.push_back(off);
    }
    auto workspaceOffset = dump::one(workspaces);
    std::vector<uptr> counts;
    for (auto off : dump::matches(base, &count, sizeof(count), 0x1000)) {
        if (off < *loaded)
            counts.push_back(off);
    }
    auto primitiveCount = dump::one(counts);
    auto serverIp = server(base);
    auto viewOffsets = view();

    dump::add("DataModel::ToRenderView1", viewOffsets[0]);
    dump::add("DataModel::ToRenderView2", viewOffsets[1]);
    dump::add("DataModel::ToRenderView3", viewOffsets[2]);
    dump::add("DataModel::ServerIP", serverIp);
    dump::add("DataModel::InstanceOffset", instanceOffset);
    dump::add("DataModel::PlaceId", placeId);
    dump::add("DataModel::GameId", gameId);
    dump::add("DataModel::CreatorId", creatorId);
    dump::add("DataModel::GameLoaded", *loaded);
    dump::add("DataModel::PlaceVersion", place);
    dump::add("DataModel::JobId", jobId);
    dump::add("DataModel::Workspace", workspaceOffset);
    dump::add("DataModel::PrimitiveCount", primitiveCount);
}

}
