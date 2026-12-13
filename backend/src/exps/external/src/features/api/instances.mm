#include "dm.hpp"
#import <Foundation/Foundation.h>
#include <charconv>

namespace api {

static constexpr size_t pageSize = 200;

static NSString* string(const std::string& value) {
    return [NSString stringWithUTF8String:value.c_str()] ?: @"";
}

static NSDictionary* item(uintptr_t inst, NSString* path) {
    return @{
        @"name": string(instance::name(inst)),
        @"class": string(instance::className(inst)),
        @"path": path
    };
}

std::pair<int, std::string> instanceRequest(const std::string& method, const std::string& path) {
    if (method != "GET")
        return {405, {}};
    if (!ready())
        return {503, {}};

    auto* client = current();
    auto epoch = client->epoch.load();
    auto game = client->game.load();
    auto inst = game;
    auto route = std::string("/instances");
    size_t offset = 0;

    if (path != "instances") {
        auto pos = sizeof("instances/") - 1;
        while (pos < path.size()) {
            auto end = path.find('/', pos);
            auto last = end == std::string::npos ? path.size() : end;
            auto first = path.data() + pos;
            auto finish = path.data() + last;
            size_t index = 0;

            if (first != finish && *first == '@') {
                ++first;
                auto result = std::from_chars(first, finish, index);
                if (first == finish || result.ec != std::errc{} || result.ptr != finish || end != std::string::npos)
                    return {404, {}};
                offset = index;
                break;
            }

            auto result = std::from_chars(first, finish, index);
            if (first == finish || result.ec != std::errc{} || result.ptr != finish)
                return {404, {}};

            auto child = instance::children(inst, index, 1);
            if (child.empty())
                return {404, {}};

            inst = child.front();
            route += "/" + std::to_string(index);
            pos = last + 1;
            if (end != std::string::npos && pos == path.size())
                return {404, {}};
        }
    }

    if (!memory::valid(inst))
        return {404, {}};

    @autoreleasepool {
        bool more = false;
        auto children = instance::children(inst, offset, pageSize, &more);
        NSMutableArray* list = [NSMutableArray arrayWithCapacity:children.size()];
        auto base = string(route);

        for (size_t i = 0; i < children.size(); ++i) {
            auto child = [base stringByAppendingFormat:@"/%zu", offset + i];
            [list addObject:item(children[i], child)];
        }

        if (client->epoch.load() != epoch || client->game.load() != game)
            return {503, {}};

        NSMutableDictionary* object = [NSMutableDictionary dictionaryWithDictionary:@{
            @"name": string(instance::name(inst)),
            @"class": string(instance::className(inst)),
            @"path": base,
            @"offset": @(offset),
            @"children": list
        }];
        if (more)
            object[@"next"] = [base stringByAppendingFormat:@"/@%zu", offset + children.size()];

        NSData* data = [NSJSONSerialization dataWithJSONObject:object options:0 error:nil];
        if (!data)
            return {500, {}};

        return {200, std::string(static_cast<const char*>(data.bytes), data.length)};
    }
}

}
