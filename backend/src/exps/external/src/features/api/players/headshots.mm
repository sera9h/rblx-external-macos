#include "dm.hpp"
#import <Foundation/Foundation.h>
#include <algorithm>

namespace api {

void loadHeadshots(Client* client, const std::vector<PlayerInfo>& players, uint64_t epoch) {
    std::vector<int64_t> missing;

    {
        std::lock_guard hold(client->playersLock);

        for (const auto& player : players) {
            if (player.id > 0 && !client->headshots.contains(player.id))
                missing.push_back(player.id);
        }
    }

    for (size_t start = 0; start < missing.size(); start += 100) {
        std::string ids;

        for (size_t i = start; i < std::min(start + 100, missing.size()); ++i) {
            if (!ids.empty())
                ids += ',';

            ids += std::to_string(missing[i]);
        }

        auto url = "https://thumbnails.roblox.com/v1/users/avatar-headshot?userIds=" + ids + "&size=48x48&format=Png&isCircular=false";
        auto response = script::http::request("GET", url, {}, {});

        if (!response.ok)
            continue;

        @autoreleasepool {
            NSData* data = [NSData dataWithBytes:response.body.data() length:response.body.size()];
            id root = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
            NSArray* list = [root isKindOfClass:[NSDictionary class]] ? root[@"data"] : nil;

            if (![list isKindOfClass:[NSArray class]] || client->epoch != epoch)
                continue;

            std::lock_guard hold(client->playersLock);

            for (id item in list) {
                NSNumber* id = [item isKindOfClass:[NSDictionary class]] ? item[@"targetId"] : nil;
                NSString* image = [item isKindOfClass:[NSDictionary class]] ? item[@"imageUrl"] : nil;

                if ([id isKindOfClass:[NSNumber class]] && [image isKindOfClass:[NSString class]])
                    client->headshots[id.longLongValue] = image.UTF8String;
            }
        }
    }
}

}
