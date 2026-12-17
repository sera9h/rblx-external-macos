#include "dm.hpp"
#include "remote.hpp"
#include <mach/machine.h>
#import <Foundation/Foundation.h>

namespace api {

static std::string status(Client* client) {
    @autoreleasepool {
        NSMutableArray* events = [NSMutableArray array];
        for (const auto& event : client->remote->take())
            [events addObject:@{
                @"count": @(event.count),
                @"from": [NSString stringWithUTF8String:event.from.c_str()] ?: @"",
                @"type": [NSString stringWithUTF8String:event.type.c_str()] ?: @"",
                @"lua": [NSString stringWithUTF8String:event.lua.c_str()] ?: @""
            }];

        NSDictionary* info = @{
            @"running": @(client->remote->running()),
            @"events": events
        };
        NSData* data = [NSJSONSerialization dataWithJSONObject:info options:0 error:nil];
        return data ? std::string(static_cast<const char*>(data.bytes), data.length) : std::string{};
    }
}

std::pair<int, std::string> remoteRequest(const std::string& method, const std::string&) {
    auto* client = current();
    if (!client || !client->remote)
        return {503, {}};

    if (method == "GET") {
        auto body = status(client);
        return body.empty() ? std::pair{500, std::string{}} : std::pair{200, std::move(body)};
    }

    if (method == "DELETE") {
        client->remote->stop();
        return {200, "{\"running\":false}"};
    }

    if (method != "POST")
        return {405, {}};
    // offsets dumped without the remote spy functions (roblox update the dumper couldn't read)
    if (!static_cast<uintptr_t>(Offsets::RemoteEvents::OnClientEvent))
        return {503, {}};
    if (!ready())
        return {409, {}};
    if (client->proc.arch != CPU_TYPE_ARM64 && client->proc.arch != CPU_TYPE_X86_64)
        return {409, {}};
    if (client->remote->running())
        return {409, status(client)};

    remote::monitor::Config cfg{};
    cfg.pid = client->proc.pid;
    cfg.fire = true;
    cfg.eventIn = true;
    cfg.unreliableFire = true;
    cfg.unreliableIn = true;
    cfg.invoke = true;
    cfg.functionIn = true;

    if (!client->remote->start(std::move(cfg)))
        return {409, status(client)};

    return {202, status(client)};
}

}
