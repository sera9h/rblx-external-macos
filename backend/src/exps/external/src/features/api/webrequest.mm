#include "dm.hpp"
#import <Foundation/Foundation.h>

namespace api {

// small synchronous GET, used to read the game name/icon and player headshots from Roblox's web api.
// returns true and fills out with the body on HTTP 200, false otherwise.
bool webGet(const std::string& url, std::string& out) {
    @autoreleasepool {
        NSString* str = [NSString stringWithUTF8String:url.c_str()];
        NSURL* nsurl = str ? [NSURL URLWithString:str] : nil;
        if (!nsurl)
            return false;

        NSURLSessionConfiguration* config = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        config.timeoutIntervalForRequest = 10;
        config.URLCache = nil;
        config.requestCachePolicy = NSURLRequestReloadIgnoringLocalCacheData;

        NSURLSession* session = [NSURLSession sessionWithConfiguration:config];
        dispatch_semaphore_t done = dispatch_semaphore_create(0);

        __block NSData* body = nil;
        __block NSInteger code = 0;

        NSURLSessionDataTask* task = [session dataTaskWithURL:nsurl completionHandler:^(NSData* data, NSURLResponse* response, NSError* error) {
            if (!error && [response isKindOfClass:[NSHTTPURLResponse class]]) {
                code = [(NSHTTPURLResponse*)response statusCode];
                body = data;
            }
            dispatch_semaphore_signal(done);
        }];
        [task resume];

        dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 12 * NSEC_PER_SEC));
        [session finishTasksAndInvalidate];

        if (code != 200 || !body)
            return false;

        out.assign(static_cast<const char*>(body.bytes), body.length);
        return true;
    }
}

}
