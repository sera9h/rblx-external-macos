#import <Foundation/Foundation.h>
#include "dm.hpp"
#include <cctype>
#include <dispatch/dispatch.h>

namespace dump {

std::string version() {
    @autoreleasepool {
        auto url = [NSURL URLWithString:@"https://clientsettingscdn.roblox.com/v1/client-version/MacPlayer"];
        auto config = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        config.URLCache = nil;
        config.requestCachePolicy = NSURLRequestReloadIgnoringLocalCacheData;

        auto session = [NSURLSession sessionWithConfiguration:config];
        auto done = dispatch_semaphore_create(0);
        __block NSData* data = nil;

        auto request = [session dataTaskWithURL:url completionHandler:^(NSData* result, NSURLResponse*, NSError*) {
            data = result;
            dispatch_semaphore_signal(done);
        }];

        [request resume];
        auto timeout = dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC);
        auto timedOut = dispatch_semaphore_wait(done, timeout);
        [session finishTasksAndInvalidate];

        if (timedOut)
            dump::couldntFind();
        if (!data)
            dump::couldntFind();

        auto text = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
        if (!text)
            dump::couldntFind();

        std::string out([text UTF8String]);
        while (!out.empty() && std::isspace(static_cast<unsigned char>(out.back())))
            out.pop_back();

        auto prefix = std::string("\"clientVersionUpload\":\"");
        auto key = out.find(prefix);
        if (key != std::string::npos) {
            auto start = key + prefix.size();
            auto end = out.find('"', start);
            if (end == std::string::npos)
                dump::couldntFind();
            out = out.substr(start, end - start);
        }

        if (out.rfind("version-", 0) != 0)
            dump::couldntFind();

        return out;
    }
}

}
