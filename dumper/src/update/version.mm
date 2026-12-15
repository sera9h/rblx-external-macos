#import <Foundation/Foundation.h>
#include "dm.hpp"
#include <cctype>
#include <dispatch/dispatch.h>
#include <libproc.h>

namespace dump {

// version of the Roblox app being dumped (CFBundleShortVersionString, e.g. 0.750.0.7502041).
// seraph compares it with the running client to warn when the offsets are out of date
std::string appVersion() {
    @autoreleasepool {
        char path[PROC_PIDPATHINFO_MAXSIZE]{};
        if (proc_pidpath(memory::pid, path, sizeof(path)) <= 0)
            return "";
        NSString* exe = [NSString stringWithUTF8String:path];
        NSString* app = [[[exe stringByDeletingLastPathComponent] stringByDeletingLastPathComponent] stringByDeletingLastPathComponent];
        NSString* value = [[NSBundle bundleWithPath:app] objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
        return [value isKindOfClass:[NSString class]] ? std::string(value.UTF8String) : "";
    }
}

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
