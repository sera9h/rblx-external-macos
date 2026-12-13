#include "dm.hpp"
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#include <CommonCrypto/CommonDigest.h>
#include <libproc.h>
#include <array>
#include <cctype>

namespace script {
namespace http {

bool focused(pid_t pid) {
    @autoreleasepool {
        return [NSWorkspace sharedWorkspace].frontmostApplication.processIdentifier == pid;
    }
}

bool unbase64(const std::string& text, std::string& out) {
    @autoreleasepool {
        NSString* input = [[[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding] autorelease];
        NSData* bytes = [[[NSData alloc] initWithBase64EncodedString:input options:0] autorelease];
        if (!bytes)
            return false;

        out = bytes.length ? std::string(static_cast<const char*>(bytes.bytes), bytes.length) : std::string{};

        return true;
    }
}

Response workspace(const Request& request) {
    @autoreleasepool {
        Response result;
        NSFileManager* files = [NSFileManager defaultManager];
        NSString* root = [NSHomeDirectory() stringByAppendingPathComponent:@"Documents/Seraph/Executor/Workspace"];

        if (![files createDirectoryAtPath:root withIntermediateDirectories:YES attributes:nil error:nil]) {
            return result;
        }

        root = [root stringByResolvingSymlinksInPath];

        auto header = [&](const char* key) -> std::string {
            auto it = request.headers.find(key);
            return it == request.headers.end() ? std::string{} : it->second;
        };
        auto name = header("Path");
        NSString* filePath = [[[NSString alloc] initWithBytes:name.data() length:name.size() encoding:NSUTF8StringEncoding] autorelease];

        if (!filePath || [filePath isAbsolutePath] || name.find('\0') != std::string::npos) {
            return result;
        }

        NSString* path = [[root stringByAppendingPathComponent:filePath] stringByStandardizingPath];

        if (![path isEqualToString:root] && ![path hasPrefix:[root stringByAppendingString:@"/"]]) {
            return result;
        }

        for (NSString* part = path; ![part isEqualToString:root]; part = [part stringByDeletingLastPathComponent]) {
            NSDictionary* info = [files attributesOfItemAtPath:part error:nil];
            if ([info[NSFileType] isEqualToString:NSFileTypeSymbolicLink]) {
                return result;
            }
        }

        auto action = header("Action");
        BOOL folder = NO;
        bool exists = [files fileExistsAtPath:path isDirectory:&folder];

        if (action == "isfile" || action == "isfolder") {
            result.body = exists && (action == "isfolder" ? folder : !folder) ? "true" : "false";
            result.ok = true;
        } else if (action == "read") {
            NSData* bytes = exists && !folder ? [NSData dataWithContentsOfFile:path options:0 error:nil] : nil;
            if (bytes) {
                result.body = [bytes base64EncodedStringWithOptions:0].UTF8String;
                result.ok = true;
            }
        } else if (action == "write" || action == "append") {
            std::string decoded;
            if ([path isEqualToString:root] || folder || !unbase64(request.body, decoded)) {
                return result;
            }

            if (![files createDirectoryAtPath:[path stringByDeletingLastPathComponent] withIntermediateDirectories:YES attributes:nil error:nil]) {
                return result;
            }

            NSData* bytes = [NSData dataWithBytes:decoded.data() length:decoded.size()];
            if (action == "append" && exists) {
                NSMutableData* data = [NSMutableData dataWithContentsOfFile:path options:0 error:nil];
                if (data) {
                    [data appendData:bytes];
                    result.ok = [data writeToFile:path options:NSDataWritingAtomic error:nil];
                }
            } else {
                result.ok = [bytes writeToFile:path options:NSDataWritingAtomic error:nil];
            }
        } else if (action == "mkdir") {
            result.ok = [files createDirectoryAtPath:path withIntermediateDirectories:YES attributes:nil error:nil];
        } else if (action == "delfile" || action == "delfolder") {
            if (![path isEqualToString:root] && exists && (action == "delfolder" ? folder : !folder))
                result.ok = [files removeItemAtPath:path error:nil];
        } else if (action == "list") {
            NSArray* names = exists && folder ? [files contentsOfDirectoryAtPath:path error:nil] : nil;
            if (names) {
                NSMutableArray* paths = [NSMutableArray array];
                NSString* prefix = [path isEqualToString:root] ? @"" : [path substringFromIndex:root.length + 1];
                for (NSString* child in [names sortedArrayUsingSelector:@selector(compare:)])
                    [paths addObject:prefix.length ? [prefix stringByAppendingPathComponent:child] : child];

                NSData* json = [NSJSONSerialization dataWithJSONObject:paths options:0 error:nil];
                if (json) {
                    result.body.assign(static_cast<const char*>(json.bytes), json.length);
                    result.ok = true;
                }
            }
        }
        result.status = result.ok ? 200 : 0;

        return result;
    }
}

static std::string asset(const std::string& data, const std::string& ext, const std::string& path, NSString* root, NSString* content) {
    if (ext.size() > 10)
        return {};

    for (unsigned char c : ext) {
        if (!std::isalnum(c) || c > 127)
            return {};
    }

    @autoreleasepool {
        NSFileManager* files = [NSFileManager defaultManager];
        NSData* bytes;
        if (path.empty()) {
            NSString* encoded = [[[NSString alloc] initWithBytes:data.data() length:data.size() encoding:NSUTF8StringEncoding] autorelease];
            bytes = [[[NSData alloc] initWithBase64EncodedString:encoded options:0] autorelease];
        } else {
            NSString* name = [NSString stringWithUTF8String:path.c_str()];
            NSString* workspace = [root stringByAppendingPathComponent:@"Workspace"];
            NSString* base = [workspace stringByResolvingSymlinksInPath];
            NSString* source = [[workspace stringByAppendingPathComponent:name] stringByResolvingSymlinksInPath];
            if (![source hasPrefix:[base stringByAppendingString:@"/"]])
                return {};
            NSDictionary* info = [files attributesOfItemAtPath:source error:nil];
            if (![info[NSFileType] isEqualToString:NSFileTypeRegular] || [info fileSize] > 0x1000000)
                return {};
            bytes = [NSData dataWithContentsOfFile:source];
        }
        if (!bytes || bytes.length > 0x1000000)
            return {};

        unsigned char hash[CC_SHA256_DIGEST_LENGTH];
        CC_SHA256(bytes.bytes, static_cast<CC_LONG>(bytes.length), hash);
        const char hex[] = "0123456789abcdef";
        std::string name;

        for (auto byte : hash) {
            name += hex[byte >> 4];
            name += hex[byte & 15];
        }

        if (!ext.empty())
            name += "." + ext;

        NSString* folder = [root stringByAppendingPathComponent:@"assets"];
        if (![files createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil])
            return {};

        NSString* link = [content stringByAppendingPathComponent:@"seraph"];
        NSString* existing = [files destinationOfSymbolicLinkAtPath:link error:nil];
        if (existing) {
            if (![existing isEqualToString:folder])
                return {};
        } else {
            if ([files fileExistsAtPath:link] || ![files createSymbolicLinkAtPath:link withDestinationPath:folder error:nil])
                return {};
        }
        NSString* filename = [NSString stringWithUTF8String:name.c_str()];
        if (![bytes writeToFile:[folder stringByAppendingPathComponent:filename] options:NSDataWritingAtomic error:nil])
            return {};

        return "rbxasset://seraph/" + name;
    }
}

std::string customasset(const std::string& data, const std::string& ext, const std::string& path) {
    @autoreleasepool {
        auto pid = memory::machPid();
        if (pid <= 0)
            return {};

        std::array<char, PROC_PIDPATHINFO_MAXSIZE> binaryPath{};
        auto length = proc_pidpath(pid, binaryPath.data(), static_cast<uint32_t>(binaryPath.size()));
        if (length <= 0 || static_cast<size_t>(length) >= binaryPath.size())
            return {};

        NSString* binary = [NSString stringWithUTF8String:binaryPath.data()];
        NSString* directory = [binary stringByDeletingLastPathComponent];
        if (![directory.lastPathComponent isEqualToString:@"MacOS"])
            return {};

        NSString* contents = [directory stringByDeletingLastPathComponent];
        NSString* content = [contents stringByAppendingPathComponent:@"Resources/content"];
        BOOL isDirectory = NO;
        if (![[NSFileManager defaultManager] fileExistsAtPath:content isDirectory:&isDirectory] || !isDirectory)
            return {};

        NSString* root = [NSHomeDirectory() stringByAppendingPathComponent:@"Documents/Seraph/Executor"];
        return asset(data, ext, path, root, content);
    }
}

bool parse(const std::string& json, Request& out) {
    out = {};
    @autoreleasepool {
        NSData* data = [NSData dataWithBytes:json.data() length:json.size()];
        if (!data)
            return false;

        id value = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
        if (![value isKindOfClass:[NSDictionary class]])
            return false;

        NSDictionary* options = value;
        NSString* url = options[@"Url"] ?: options[@"url"];
        if (![url isKindOfClass:[NSString class]] || url.length == 0)
            return false;
        out.url = url.UTF8String;

        NSString* method = options[@"Method"] ?: options[@"method"];
        if ([method isKindOfClass:[NSString class]] && method.length)
            out.method = method.UTF8String;
        for (auto& c : out.method)
            c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
        if (out.method.empty())
            out.method = "GET";

        id body = options[@"Body"] ?: options[@"body"];
        if ([body isKindOfClass:[NSString class]]) {
            NSData* bytes = [body dataUsingEncoding:NSUTF8StringEncoding];
            if (bytes.length)
                out.body.assign(static_cast<const char*>(bytes.bytes), bytes.length);
        }
        else if ([body isKindOfClass:[NSNumber class]])
            out.body = [[body stringValue] UTF8String];

        id headers = options[@"Headers"] ?: options[@"headers"];
        if ([headers isKindOfClass:[NSDictionary class]]) {
            for (NSString* key in headers) {
                id value = headers[key];
                if (![key isKindOfClass:[NSString class]])
                    continue;
                if ([value isKindOfClass:[NSString class]])
                    out.headers[key.UTF8String] = [value UTF8String];
                else if ([value isKindOfClass:[NSNumber class]])
                    out.headers[key.UTF8String] = [[value stringValue] UTF8String];
            }
        }
        return true;
    }
}

}
}
