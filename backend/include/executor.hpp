#pragma once

#include "memory.hpp"
#include <map>
#include <vector>
#include <string>
#include <mutex>

namespace api { struct Client; }

#ifdef __OBJC__
@class NSURLSession;
@class NSURLSessionWebSocketTask;
#endif

namespace script {

using uptr = uintptr_t;

struct Data {
    uptr game;
    uptr sc;
    uptr plm;
};

struct Bridge {
    uptr load;
    uptr http;
    uptr byte;
    uptr scriptable;
};

bool findBridge(uptr game, Bridge& out);
void runApi();
std::vector<uint8_t> packageSource(std::string text);

struct Saved {
    uptr sc;
    uptr plm;
    uptr inst;
    uptr bc;
    uptr data;
    uptr size;
    uptr self;
    uint8_t bypass;
    uptr buf;
    uptr len;
};

std::string env();
std::string syntax(const std::string& text);
std::vector<uint8_t> packageText(const std::string& text, std::string* error = nullptr);
std::vector<uint8_t> package(const std::string& path);
bool attached();
bool open(Data& data);
uptr bytecode(uptr inst);
uptr bytecode(uptr inst, uptr offset, uptr limit);
std::string getbytecode(uptr inst);
std::string getscripthash(uptr inst);
bool fresh(uptr inst);
uptr donor(const Data& data);
bool swap(const Data& data, uptr inst, const std::vector<uint8_t>& buf, Saved& out);
void rst(const Saved& saved);

namespace http {

struct Buffer {
    std::string body;
    std::map<std::string, std::string> headers;
    std::string statusMessage;
};

struct Request {
    std::string method = "GET";
    std::string url;
    std::map<std::string, std::string> headers;
    std::string body;
};

struct Response {
    bool ok = false;
    int status = 0;
    std::string message;
    std::map<std::string, std::string> headers;
    std::string body;
};

bool parse(const std::string& json, Request& out);
bool unbase64(const std::string& text, std::string& out);
bool focused(pid_t pid);
Response workspace(const Request& req);
std::string customasset(const std::string& data, const std::string& ext, const std::string& path);
Response request(const Request& req);
Response request(const std::string& method, const std::string& url, const std::map<std::string, std::string>& headers, const std::string& body);

}

namespace websocket {

struct Event {
    int id;
    std::string type;
    std::string data;
};

#ifdef __OBJC__
struct State {
    std::mutex lock;
    bool closed = false;
    int next = 1;
    std::vector<Event> pending;
    std::map<int, NSURLSessionWebSocketTask*> sockets;
    NSURLSession* session = nullptr;
    ~State();
};
#endif

void clear(api::Client& client);

int connect(const std::string& url);
bool send(int id, const std::string& data);
void close(int id);
bool active();
std::vector<Event> events();

}

}
