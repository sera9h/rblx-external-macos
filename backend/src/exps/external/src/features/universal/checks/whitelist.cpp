#include "dm.hpp"
#include <algorithm>
#include <cctype>

namespace checks {

static std::string lower(std::string text) {
    for (auto& c : text)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    return text;
}

bool whitelisted(uintptr_t player, const std::vector<std::string>& list) {
    auto name = lower(instance::name(player));
    if (name.empty())
        return false;

    return std::find(list.begin(), list.end(), name) != list.end();
}

bool skip(uintptr_t player, uintptr_t local, const std::vector<std::string>& list, bool friendcheck) {
    const auto& whitelist = config::current().whitelist;
    const auto& players = whitelist.universal ? whitelist.players : list;
    return whitelisted(player, players) || (player != local && friendcheck && friends(player, local));
}

}
