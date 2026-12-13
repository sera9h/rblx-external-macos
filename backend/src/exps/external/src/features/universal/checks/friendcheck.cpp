#include "dm.hpp"
#include <chrono>
#include <unordered_map>

namespace checks {

static thread_local std::unordered_map<int64_t, FriendStatus> saved;
static thread_local std::chrono::steady_clock::time_point next;
static thread_local uint64_t epoch;
static thread_local int64_t owner;
static thread_local bool ready;

static bool refresh(uintptr_t local) {
    auto now = std::chrono::steady_clock::now();
    auto current = api::current()->epoch.load();
    auto id = memory::read<int64_t>(local + Offsets::Player::UserId);

    if (epoch == current && owner == id && now < next)
        return ready;

    saved.clear();
    ready = false;
    epoch = current;
    owner = id;
    next = now + std::chrono::seconds(1);

    auto service = services::FriendService();
    if (id <= 0 || !memory::valid(service))
        return false;

    auto entries = memory::read<uintptr_t>(service + Offsets::FriendService::Entries);
    auto count = memory::read<size_t>(service + Offsets::FriendService::Count);
    if (!memory::valid(entries) || !count || count > 4096)
        return false;

    std::vector<uintptr_t> nodes(count);
    if (!memory::read(entries, nodes.data(), nodes.size() * sizeof(uintptr_t)))
        return false;

    for (auto node : nodes) {
        FriendNode data{};
        if (!memory::valid(node) || !memory::read(node, &data, sizeof(data)))
            continue;
        if (data.status < static_cast<uint32_t>(FriendStatus::NotFriends) || data.status > static_cast<uint32_t>(FriendStatus::IncomingFriendRequest))
            continue;

        int64_t other = 0;
        if (data.userId == id)
            other = data.otherId;
        else if (data.otherId == id)
            other = data.userId;
        if (other <= 0)
            continue;

        auto status = static_cast<FriendStatus>(data.status);
        auto found = saved.find(other);
        if (found == saved.end() || status == FriendStatus::Friends)
            saved[other] = status;
    }

    ready = true;
    return ready;
}

FriendStatus friendStatus(uintptr_t player, uintptr_t local) {
    if (player == local)
        return FriendStatus::LocalPlayer;
    if (!memory::valid(player) || !memory::valid(local) || !refresh(local))
        return FriendStatus::NotFriends;

    auto id = memory::read<int64_t>(player + Offsets::Player::UserId);
    if (id <= 0)
        return FriendStatus::NotFriends;

    auto found = saved.find(id);
    return found == saved.end() ? FriendStatus::NotFriends : found->second;
}

bool friends(uintptr_t player, uintptr_t local) {
    return friendStatus(player, local) == FriendStatus::Friends;
}

}
