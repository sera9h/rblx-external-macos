#include "dm.hpp"
#import <Foundation/Foundation.h>
#include <mutex>

namespace {

using State = script::websocket::State;

std::shared_ptr<State> state() {
    auto* client = api::current();
    std::lock_guard hold(client->lock);

    if (!client->ws)
        client->ws = std::make_shared<State>();

    return client->ws;
}

bool event(const std::shared_ptr<State>& ws, int id, const std::string& type, const std::string& data = {}) {
    if (!ws)
        return false;

    std::lock_guard hold(ws->lock);
    auto found = ws->sockets.find(id);

    if (found == ws->sockets.end())
        return false;

    if (type == "close" || type == "error")
        ws->sockets.erase(found);

    ws->pending.push_back({id, type, data});
    return true;
}

}

@interface SocketDelegate : NSObject <NSURLSessionWebSocketDelegate> {
@public
    std::weak_ptr<State> ws;
}
@end

@implementation SocketDelegate

- (void)URLSession:(NSURLSession*)session webSocketTask:(NSURLSessionWebSocketTask*)task didOpenWithProtocol:(NSString*)protocol {
    event(ws.lock(), static_cast<int>(task.taskDescription.intValue), "open");
}

- (void)URLSession:(NSURLSession*)session webSocketTask:(NSURLSessionWebSocketTask*)task didCloseWithCode:(NSURLSessionWebSocketCloseCode)code reason:(NSData*)reason {
    event(ws.lock(), static_cast<int>(task.taskDescription.intValue), "close");
}

- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    if (error)
        event(ws.lock(), static_cast<int>(task.taskDescription.intValue), "error", error.localizedDescription.UTF8String ?: "error");
}
@end

namespace {

void receive(std::weak_ptr<State> ws, int id, NSURLSessionWebSocketTask* socket) {
    [socket receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage* message, NSError* error) {
        if (error)
            return;

        NSData* bytes = message.type == NSURLSessionWebSocketMessageTypeData ? message.data : [message.string dataUsingEncoding:NSUTF8StringEncoding];

        if (event(ws.lock(), id, "message", bytes.length ? std::string(static_cast<const char*>(bytes.bytes), bytes.length) : std::string{}))
            receive(ws, id, socket);
    }];
}

}

namespace script::websocket {

State::~State() {
    [session invalidateAndCancel];
}

int connect(const std::string& url) {
    @autoreleasepool {
        NSString* text = [[NSString alloc] initWithBytes:url.data() length:url.size() encoding:NSUTF8StringEncoding];
        NSURL* address = [NSURL URLWithString:text];

        if (!address || !([address.scheme isEqualToString:@"ws"] || [address.scheme isEqualToString:@"wss"]))
            return 0;

        auto ws = state();
        std::lock_guard hold(ws->lock);

        if (ws->closed)
            return 0;

        if (!ws->session) {
            SocketDelegate* delegate = [SocketDelegate new];
            delegate->ws = ws;
            ws->session = [NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration] delegate:delegate delegateQueue:nil];
        }

        NSURLSessionWebSocketTask* socket = [ws->session webSocketTaskWithURL:address];

        if (!socket)
            return 0;

        int id = ws->next++;
        ws->sockets[id] = socket;

        socket.taskDescription = [NSString stringWithFormat:@"%d", id];
        [socket resume];
        receive(ws, id, socket);

        return id;
    }
}

bool send(int id, const std::string& data) {
    @autoreleasepool {
        auto ws = state();
        std::weak_ptr<State> weak = ws;
        NSURLSessionWebSocketTask* socket;

        {
            std::lock_guard hold(ws->lock);
            auto found = ws->sockets.find(id);

            if (found == ws->sockets.end())
                return false;

            socket = found->second;
        }

        NSString* text = [[NSString alloc] initWithBytes:data.data() length:data.size() encoding:NSUTF8StringEncoding];
        NSURLSessionWebSocketMessage* message;

        if (text)
            message = [[NSURLSessionWebSocketMessage alloc] initWithString:text];
        else
            message = [[NSURLSessionWebSocketMessage alloc] initWithData:[NSData dataWithBytes:data.data() length:data.size()]];

        [socket sendMessage:message completionHandler:^(NSError* error) {
            if (error)
                event(weak.lock(), id, "error", error.localizedDescription.UTF8String ?: "error");
        }];

        return true;
    }
}

void close(int id) {
    auto ws = state();
    std::lock_guard hold(ws->lock);
    auto found = ws->sockets.find(id);

    if (found == ws->sockets.end())
        return;

    [found->second cancelWithCloseCode:NSURLSessionWebSocketCloseCodeNormalClosure reason:nil];
    ws->sockets.erase(found);
}

void clear(api::Client& client) {
    std::shared_ptr<State> ws;

    {
        std::lock_guard hold(client.lock);
        ws.swap(client.ws);
    }

    if (!ws)
        return;

    NSURLSession* session;

    {
        std::lock_guard hold(ws->lock);
        ws->closed = true;
        ws->sockets.clear();
        ws->pending.clear();
        session = ws->session;
        ws->session = nil;
    }

    [session invalidateAndCancel];
}

bool active() {
    auto ws = state();
    std::lock_guard hold(ws->lock);

    return !ws->sockets.empty() || !ws->pending.empty();
}

std::vector<Event> events() {
    auto ws = state();
    std::lock_guard hold(ws->lock);

    std::vector<Event> out;
    out.swap(ws->pending);

    return out;
}

}
