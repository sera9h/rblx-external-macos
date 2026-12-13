#include "dm.hpp"
#import <Foundation/Foundation.h>
#include <mutex>
#include <unordered_map>

namespace api {

static std::string gameName(uint64_t universe) {
    static std::mutex lock;
    static std::unordered_map<uint64_t, std::string> names;
    std::lock_guard hold(lock);

    auto found = names.find(universe);
    if (found != names.end())
        return found->second;

    auto response = script::http::request("GET", "https://games.roblox.com/v1/games?universeIds=" + std::to_string(universe), {}, {});
    if (!response.ok)
        return {};

    @autoreleasepool {
        NSData* data = [NSData dataWithBytes:response.body.data() length:response.body.size()];
        id root = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
        NSArray* games = [root isKindOfClass:[NSDictionary class]] ? root[@"data"] : nil;
        NSDictionary* game = [games isKindOfClass:[NSArray class]] ? games.firstObject : nil;
        NSString* name = [game isKindOfClass:[NSDictionary class]] ? game[@"name"] : nil;
        if (![name isKindOfClass:[NSString class]] || name.length == 0)
            return {};

        auto value = std::string(name.UTF8String);
        names[universe] = value;
        return value;
    }
}

static std::string gameIcon(uint64_t universe) {
    static std::mutex lock;
    static std::unordered_map<uint64_t, std::string> icons;
    std::lock_guard hold(lock);

    auto found = icons.find(universe);
    if (found != icons.end())
        return found->second;

    auto response = script::http::request("GET", "https://thumbnails.roblox.com/v1/games/icons?universeIds=" + std::to_string(universe) + "&size=150x150&format=Png&isCircular=false", {}, {});
    if (!response.ok)
        return {};

    @autoreleasepool {
        NSData* data = [NSData dataWithBytes:response.body.data() length:response.body.size()];
        id root = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
        NSArray* list = [root isKindOfClass:[NSDictionary class]] ? root[@"data"] : nil;
        NSDictionary* item = [list isKindOfClass:[NSArray class]] ? list.firstObject : nil;
        NSString* url = [item isKindOfClass:[NSDictionary class]] ? item[@"imageUrl"] : nil;
        if (![url isKindOfClass:[NSString class]] || url.length == 0)
            return {};

        auto value = std::string(url.UTF8String);
        icons[universe] = value;
        return value;
    }
}

std::pair<int, std::string> gameRequest(const std::string& method, const std::string& path) {
    if (method != "GET")
        return {405, {}};
    if (path != "game" || !ready())
        return {503, {}};

    auto game = current()->game.load();
    auto place = datamodel::placeId(game);
    auto universe = datamodel::gameId(game);
    if (!place || !universe)
        return {503, {}};

    auto name = gameName(universe);
    auto icon = gameIcon(universe);
    @autoreleasepool {
        NSDictionary* info = @{
            @"placeId": @(place),
            @"universeId": @(universe),
            @"name": [NSString stringWithUTF8String:name.c_str()] ?: @"",
            @"icon": [NSString stringWithUTF8String:icon.c_str()] ?: @""
        };
        NSData* data = [NSJSONSerialization dataWithJSONObject:info options:0 error:nil];
        if (!data)
            return {500, {}};

        return {200, std::string(static_cast<const char*>(data.bytes), data.length)};
    }
}

}
