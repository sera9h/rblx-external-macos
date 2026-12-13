#include "dm.hpp"

namespace friendservice {

static bool nodes(uptr entries, size_t count, int64_t id) {
    if (!memory::valid(entries) || !count || count > 4096)
        return false;

    std::vector<uptr> list(count);
    if (!memory::read(entries, list.data(), list.size() * sizeof(uptr)))
        return false;

    bool found = false;

    for (auto ptr : list) {
        if (!ptr)
            continue;

        Node node{};
        if (!memory::valid(ptr) || !memory::read(ptr, &node, sizeof(node)))
            return false;
        if (node.userId <= 0 || node.otherId <= 0 || node.status > 4)
            return false;

        if (node.userId == id || node.otherId == id)
            found = true;
    }

    return found;
}

void scan() {
    auto service = services::FriendService();
    auto players = services::PlayerService();
    auto local = memory::read<uptr>(players + dump::get("Player::LocalPlayer"));
    auto id = memory::read<int64_t>(local + dump::get("Player::UserId"));
    std::vector<uptr> found;

    if (!memory::valid(service) || !memory::valid(local) || id <= 0)
        dump::couldntFind();

    for (uptr off = 0; off < 0x400; off += sizeof(uptr)) {
        auto entries = memory::read<uptr>(service + off);
        auto count = memory::read<size_t>(service + off + sizeof(uptr));

        if (nodes(entries, count, id))
            found.push_back(off);
    }

    uptr entries = 0;
    if (found.empty() && rtti::name(service) == "RBX::FriendService") {
        entries = arch::isX86() ? x86::friendCache() : arm64::friendCache();
        auto buckets = memory::read<uptr>(service + entries);
        auto count = memory::read<size_t>(service + entries + sizeof(uptr));
        if (count > 4096 || (count && (!memory::valid(buckets) || (count & (count - 1)))))
            dump::couldntFind();
    } else {
        entries = dump::one(found);
    }
    dump::add("FriendService::Entries", entries);
    dump::add("FriendService::Count", entries + sizeof(uptr));
}

}
