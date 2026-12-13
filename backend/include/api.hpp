#pragma once

#include "config.hpp"
#include "features.hpp"
#include "tasks.hpp"
#include <atomic>
#include <thread>
#include <functional>
#include <deque>
#include <array>
#include <unordered_map>
#include <map>
#include <type_traits>
#include <cstring>

namespace httplib {
class Server;
struct Request;
struct Response;
}

namespace api {

class Server {
public:
    std::function<std::pair<int, std::string>(const std::string&, const std::string&, const std::string&)> route;
    explicit Server(std::shared_ptr<config::State> settings);
    ~Server();

    bool start(uint16_t port);
    void stop();

private:
    void client(const httplib::Request& request, httplib::Response& response);

    std::shared_ptr<config::State> settings;
    std::unique_ptr<httplib::Server> http;
    std::thread thread;
};

}

namespace api {

struct Process {
    pid_t pid = 0;
    uint64_t sec = 0;
    uint64_t usec = 0;
    cpu_type_t arch = 0;
    uintptr_t image = 0;
    bool ready = false;

    bool operator==(const Process& other) const {
        return pid == other.pid && sec == other.sec && usec == other.usec;
    }
};

std::vector<Process> robloxProcesses();

struct Attachment {
    memory::Target target;

    ~Attachment();
};

struct PlayerInfo {
    std::string name;
    std::string displayName;
    int64_t id;
};

struct Store {
    struct Value {
        uintptr_t owner = 0;
        uintptr_t address = 0;
        std::vector<uint8_t> bytes;
    };
    std::map<std::pair<std::string, uintptr_t>, Value> values;

    template <typename T = float>
    void set(const char* name, uintptr_t owner, uintptr_t offset, const char* field = "value") {
        const auto& settings = config::current();

        T value;
        if constexpr (std::is_same_v<T, bool>)
            value = settings.boolean(name, field);
        else
            value = settings.number(name, field);

        setValue(name, owner, offset, value);
    }

    template <typename T>
    void setValue(const char* name, uintptr_t owner, uintptr_t offset, const T& value, const char* setting = nullptr) {
        const auto& settings = config::current();
        setValueIf(name, owner, offset, value, settings.boolean(setting ? setting : name, "enabled"));
    }

    template <typename T>
    void setValueIf(const char* name, uintptr_t owner, uintptr_t offset, const T& value, bool enabled) {
        auto& saved = values[{name, offset}];
        auto address = owner + offset;

        if (saved.owner != owner || saved.address != address)
            saved = {owner, address, {}};

        if (!memory::valid(owner))
            return;

        if (enabled) {
            if (saved.bytes.empty()) {
                saved.bytes.resize(sizeof(T));
                if (!memory::read(address, saved.bytes.data(), saved.bytes.size())) {
                    saved.bytes.clear();
                    return;
                }
            }

            T current{};
            if (memory::read(address, &current, sizeof(current)) && std::memcmp(&current, &value, sizeof(value)))
                memory::write(address, value);
        } else if (!saved.bytes.empty() && memory::write(address, saved.bytes.data(), saved.bytes.size())) {
            saved.bytes.clear();
        }
    }
};

}

namespace script::websocket { struct State; }
namespace remote::monitor { class Capture; }

namespace api {

struct Client {
    std::thread fly;
    std::thread freecam;
    std::thread aim;
    std::atomic_bool flying = false;
    std::atomic_bool moved = false;
    std::atomic<uintptr_t> silentTarget{0};
    bool click = false;
    tasks::State calls;
    esp::Frames frames;
    std::mutex framesLock;
    std::atomic_bool overlayVisible = false;
    radar::Snapshot radar;
    std::mutex radarLock;
    std::unordered_map<uintptr_t, esp::stabilizer::Pose> poses; // overlay worker thread only
    uint64_t posesEpoch = 0; // overlay worker thread only
    std::unordered_map<int64_t, std::string> headshots;
    std::mutex wall;
    std::mutex playersLock;
    std::shared_ptr<const std::vector<basepart::Data>> walls;
    std::shared_ptr<const std::vector<basepart::Data>> radarParts;
    std::atomic<uintptr_t> game{0};
    std::atomic<uint64_t> epoch{0};
    std::atomic_bool input = false;
    std::atomic<uint64_t> inputId{UINT64_MAX};
    std::array<std::atomic_bool, 128> keys{};
    std::shared_ptr<script::websocket::State> ws;
    std::shared_ptr<remote::monitor::Capture> remote;
    localplayer::Cache player;
    humanoids::Cache npcs;
    Store saved;
    std::mutex lock;
    std::deque<std::string> jobs;
    uint64_t nextId = 0;
    Process proc;
    std::shared_ptr<config::State> settings;
    Server server;
    std::shared_ptr<Attachment> handle;

    explicit Client(const config::Data& defaults);
    bool attach(const Process& value);
    void detach();
    void clear();
};

void loadHeadshots(Client* client, const std::vector<PlayerInfo>& players, uint64_t epoch);

void bind(Client* client);
bool refresh();
bool ready();
bool stopping();
Client* current();
bool nextScript(std::string& source);
std::pair<int, std::string> playerRequest(const std::string& method, const std::string& path, const std::string& body);
std::pair<int, std::string> instanceRequest(const std::string& method, const std::string& path);
std::pair<int, std::string> gameRequest(const std::string& method, const std::string& path);
std::pair<int, std::string> remoteRequest(const std::string& method, const std::string& path);
Store& store();

namespace universal::tptoplayer {

std::pair<int, std::string> request(const std::string& method, const std::string& path);

}

class Core {
public:
    explicit Core(const config::Data& defaults);
    int run();

    bool update(std::vector<Process> processes);

private:
    config::Data defaults;
    std::vector<std::unique_ptr<Client>> clients;
};

}
