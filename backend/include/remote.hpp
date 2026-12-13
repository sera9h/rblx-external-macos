#pragma once

#include "memory.hpp"

#include <mach/mach_vm.h>

#include <memory>
#include <array>
#include <string>
#include <atomic>
#include <unordered_map>
#include <vector>
#include <deque>
#include <cstddef>
#include <functional>
#include <mutex>
#include <thread>

namespace remote::structs {

inline constexpr uint64_t ContextMarker = 0x000000004e454559ULL;
inline constexpr uint32_t RecordMagic = 0x00584f4eU;

inline constexpr size_t RingHeaderBytes = 4096;
inline constexpr size_t RingCapacity = 4 * 1024 * 1024;
inline constexpr size_t RingTotalBytes = RingHeaderBytes + RingCapacity;

inline constexpr uint32_t MaxDepth = 16;
inline constexpr uint32_t MaxArgs = 64;
inline constexpr uint32_t MaxItems = 512;
inline constexpr uint32_t MaxString = 16384;
inline constexpr uint32_t MaxBuffer = 65536;
inline constexpr uint32_t MaxPathDepth = 48;
inline constexpr uint32_t MaxEventBytes = 256 * 1024;

enum class HookRole : uint32_t {
    EventFire = 1,
    EventIn = 2,
    UnreliableFire = 3,
    UnreliableIn = 4,
    FunctionInvoke = 5,
    FunctionIn = 6,
};

enum class EventKind : uint32_t {
    FireServer = 1,
    OnClientEvent = 2,
    UnreliableFireServer = 3,
    UnreliableOnClientEvent = 4,
    InvokeServer = 5,
    OnClientInvoke = 6,
    InvokeServerReturn = 7,
    InvokeServerError = 8,
};

namespace flag {
    inline constexpr uint32_t None = 0;
    inline constexpr uint32_t HasInvokeId = 1u << 0;
    inline constexpr uint32_t TupleTruncated = 1u << 1;
    inline constexpr uint32_t TupleMissing = 1u << 2;
    inline constexpr uint32_t EventTruncated = 1u << 3;
}

enum class ValueTag : uint8_t {
    Nil = 0,
    Bool = 1,
    Int32 = 2,
    Int64 = 3,
    Float = 4,
    Double = 5,
    String = 6,
    Buffer = 7,
    Instance = 32,
    ObjectRef = 33,
    Array = 34,
    Dictionary = 35,
    Unknown = 36,
    Truncated = 37,
    Native = 38,
};

struct RingHeader {
    uint64_t lock;
    uint64_t writePos;
    uint64_t readPos;
    uint64_t totalEvents;
    uint64_t droppedFull;
    uint64_t droppedBusy;
    uint64_t capacity;
    uint64_t reserved;
};
static_assert(sizeof(RingHeader) == 64);

struct EventRecordHeader {
    uint32_t magic;
    uint32_t recordBytes;
    uint64_t sequence;
    uint32_t kind;
    uint32_t flags;
    uint64_t remotePtr;
    int32_t invokeId;
    uint32_t totalArgs;
    uint32_t capturedArgs;
    uint32_t reserved;
};
static_assert(sizeof(EventRecordHeader) == 48);

struct ResolvedTypes {
    uintptr_t typeNull;
    uintptr_t typeInstance;
    uintptr_t typeObject;
    uintptr_t typeBool;
    uintptr_t typeFloat;
    uintptr_t typeInt32;
    uintptr_t typeInt64;
    uintptr_t typeDouble;
    uintptr_t typeString;
    uintptr_t typeArray;
    uintptr_t typeDictionary;
    uintptr_t typeBuffer;
    uintptr_t typeBinaryString;
    uintptr_t typeContentId;
};

struct HookContext {
    uintptr_t original;
    uint64_t active;
    uintptr_t filter;
    uintptr_t offset;
    uint32_t role;
    uint32_t returns;
    uintptr_t ring;
    uintptr_t desc;
    uintptr_t success;
    uintptr_t error;
    uintptr_t free;
    uintptr_t textStart;
    uintptr_t textEnd;
    uint32_t toString;
    uint32_t reserved;
    ResolvedTypes types;
    uintptr_t stringFlag, stringLength, classDesc, className, nameContainer, name, parent;
};

static_assert(offsetof(HookContext, original) == 0);
static_assert(offsetof(HookContext, active) == 8);
static_assert(offsetof(HookContext, filter) == 16);
static_assert(offsetof(HookContext, offset) == 24);
static_assert(sizeof(HookContext) <= 16384);

}

namespace remote::core {

bool check(uintptr_t addr, const uint8_t* want, size_t len);
bool dead(task_t task);

template <size_t N>
inline bool check(uintptr_t addr, const std::array<uint8_t, N>& want) {
    return check(addr, want.data(), want.size());
}

struct Hook {
    memory::Hook hook{};
    uintptr_t slot = 0;
    uintptr_t original = 0;
    bool vtable = false;
    vm_prot_t prot = 0;
    mach_vm_address_t page = 0;
    size_t active = 0;

    bool install(task_t task, uintptr_t slotAddr, uintptr_t origAddr, const uint8_t* prologue, size_t prologueLen, bool vtableSlot, std::vector<uint8_t> code, uint64_t marker, const void* data, size_t dataLen, size_t activeField);
    bool remove(task_t task);
};

}

namespace remote::decode {

struct Value;

struct DictEntry {
    bool valid = false;
    uint32_t nameSize = 0;
    std::string name;
    std::shared_ptr<Value> value;
};

struct Value {
    structs::ValueTag tag = structs::ValueTag::Nil;
    bool boolean = false;
    int32_t i32 = 0;
    int64_t i64 = 0;
    float f32 = 0.0f;
    double f64 = 0.0;
    uint8_t flag = 0;
    uint32_t length = 0;
    std::string bytes;
    uint64_t object = 0;
    bool pathValid = false;
    std::vector<std::string> path;
    uint32_t items = 0;
    std::vector<Value> array;
    std::vector<DictEntry> dict;
    uint64_t type = 0;
    std::array<uint8_t, 64> raw{};
};

struct Event {
    structs::EventRecordHeader header{};
    bool pathValid = false;
    std::vector<std::string> path;
    std::string className;
    std::vector<Value> args;
    bool error = false;
};

bool parse(const uint8_t* data, size_t size, Event& out);
}

namespace remote::format {

bool isIdent(const std::string& name);

class Enums {
public:
    explicit Enums(uintptr_t base);

    std::string enumValue(uintptr_t type, uint32_t value);
    std::string typeName(uintptr_t type);
    static std::string index(const std::string& name);

private:
    struct Enum {
        std::string name;
        std::unordered_map<uint32_t, std::string> values;
        bool loaded = false;
    };

    void registry();
    const Enum* items(uintptr_t type);

    uintptr_t base = 0;
    bool loaded = false;
    std::unordered_map<uintptr_t, Enum> addresses;
    std::unordered_map<uintptr_t, std::string> names;
};

struct Event {
    uint64_t count = 0;
    std::string from;
    std::string type;
    std::string lua;
};

struct Options {
    bool raw = false;
    bool compact = false;
};

class Writer {
public:
    Writer(uintptr_t base, Enums& enums);

    Event event(const decode::Event& ev, const Options& opts);
    std::string value(const decode::Value& v, int indent = 0);
    static const char* kind(structs::EventKind kind);

private:
    std::string path(const std::vector<std::string>& segs) const;
    std::string livePath(uintptr_t ptr) const;
    std::string rawValue(const decode::Value& v, int indent);
    std::string native(const decode::Value& v);

    uintptr_t base = 0;
    Enums& enums;
};

}

namespace remote::target {

struct Stub {
    std::vector<uint8_t> code;
    uintptr_t offset = 0;
};

Stub stub();
structs::ResolvedTypes types(uintptr_t base);

}

namespace remote::monitor {

struct Config {
    pid_t pid = 0;
    bool fire = false;
    bool eventIn = false;
    bool unreliableFire = false;
    bool unreliableIn = false;
    bool invoke = false;
    bool functionIn = false;
    bool returns = true;
    std::string filter;
    format::Options format{};
    std::function<void(format::Event)> event;
};

class Session {
public:
    explicit Session(Config cfg);
    ~Session();

    int run(const std::function<bool()>& stop);

private:
    bool install();
    void remove();
    size_t drain(format::Writer& writer);
    bool slice(uint64_t start, size_t len, std::vector<uint8_t>& out);

    Config cfg;
    memory::Target target{};
    uintptr_t ring = 0;
    uint64_t readPos = 0;
    std::vector<core::Hook> hooks;
};

class Capture {
public:
    ~Capture();

    bool start(Config cfg);
    void stop();
    bool running() const;
    std::vector<format::Event> take();

private:
    mutable std::mutex lock;
    std::thread thread;
    std::deque<format::Event> events;
    std::atomic_bool stopFlag = false;
    std::atomic_bool active = false;
};

}
