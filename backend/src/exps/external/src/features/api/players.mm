#include "dm.hpp"
#import <Foundation/Foundation.h>

namespace api {

static std::pair<int, std::string> playerList() {
    if (!ready())
        return {503, {}};

    auto* client = current();
    auto epoch = client->epoch.load();
    std::vector<PlayerInfo> players;

    for (auto player : gov::players()) {
        auto name = instance::name(player);
        auto displayName = memory::readString(player + Offsets::Player::DisplayName);
        auto id = memory::read<int64_t>(player + Offsets::Player::UserId);

        if (!name.empty() && id > 0)
            players.push_back({std::move(name), std::move(displayName), id});
    }

    loadHeadshots(client, players, epoch);

    @autoreleasepool {
        NSMutableArray* list = [NSMutableArray arrayWithCapacity:players.size()];
        std::lock_guard hold(client->playersLock);

        for (const auto& player : players) {
            auto found = client->headshots.find(player.id);
            NSString* image = found == client->headshots.end() ? @"" : [NSString stringWithUTF8String:found->second.c_str()];

            [list addObject:@{
                @"username": [NSString stringWithUTF8String:player.name.c_str()],
                @"displayName": [NSString stringWithUTF8String:player.displayName.c_str()] ?: @"",
                @"userId": @(player.id),
                @"headshot": image
            }];
        }

        NSData* data = [NSJSONSerialization dataWithJSONObject:list options:0 error:nil];
        if (!data)
            return {500, {}};

        return {200, std::string(static_cast<const char*>(data.bytes), data.length)};
    }
}

std::pair<int, std::string> playerRequest(const std::string& method, const std::string& path, const std::string&) {
    if (path == "players")
        return method == "GET" ? playerList() : std::pair{405, std::string{}};

    return universal::tptoplayer::request(method, path);
}

}
