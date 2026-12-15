#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <mach/mach.h>
#include <chrono>
#include <optional>
#include <array>
#include <cstddef>
#include <map>

namespace memory {

using uptr = uintptr_t;

struct Segment {
    uptr start;
    size_t size;
    std::string name;
};

extern pid_t pid;
extern std::vector<Segment> segments;
extern uptr stringFlag;
extern uptr stringLength;
extern uptr stringData;
extern uptr stringShort;

bool valid(uptr addr);
bool read(uptr addr, void* out, size_t size);
std::string readString(uptr addr);
std::string rawString(uptr addr);
void setTask(task_t t);
task_t machTask();
bool inImage(uptr addr);
void cache(bool enabled);
bool attach(pid_t wanted = 0);
uptr base();
void close();

template <typename T>
T read(uptr addr) {
    T v{};
    if (!memory::read(addr, &v, sizeof(v)))
        return {};
    return v;
}

}

namespace text {

std::vector<uintptr_t> strings(const std::string& wanted);

}

namespace fastflags {
void scan();
}

namespace renderer {
struct Layout {
    uintptr_t technique;
    uintptr_t begin;
    uintptr_t end;
    uintptr_t stride;
    uintptr_t queue;
    uintptr_t context;
    uintptr_t indices;
    uintptr_t slot;
    uintptr_t minX;
    uintptr_t minZ;
    uintptr_t maxX;
    uintptr_t maxZ;
    uintptr_t raster;
    uintptr_t blend;
    uintptr_t owner;
};
void scan();
}

namespace arch {

using uptr = uintptr_t;

struct Raycast {
    uptr desc;
    uptr offset;
    uptr function;
};

bool load(uptr image);
const char* name();
bool isX86();
std::vector<uptr> fields(const std::string& name, const std::string& owner = {}, uptr object = 0);
void raycast();
void log();
void tasks();
std::optional<uptr> loaded(uptr base);
uptr requireBypass();

}

namespace instance {

using uptr = uintptr_t;

struct Layout {
    uptr nameBase = 0;
    uptr name = 0;
    uptr descriptor = 0;
    uptr className = 0;
    uptr children = 0;
};

extern Layout layout;

std::string name(uptr inst);
std::string className(uptr inst);
std::vector<uptr> children(uptr inst);
uptr findFirstChild(uptr inst, const std::string& wanted);
uptr findFirstChildOfClass(const std::string& path);
uptr walk(const std::string& path);
uptr walk(uptr inst, const std::string& path);
void scan();

}

namespace gov {

using uptr = uintptr_t;

struct Model {
    uptr slot;
    uptr object;
};

struct Game {
    uptr inst;
    instance::Layout layout;
};

struct Chain {
    uptr slot;
    uptr fake;
    uptr game;
    intptr_t offset;
    instance::Layout layout;
};

bool owns(const Model& model);
void scan();

}

namespace player {

using uptr = uintptr_t;

uptr scan();

}

namespace friendservice {

using uptr = uintptr_t;

struct Node {
    uptr prev;
    uptr next;
    int64_t userId;
    int64_t otherId;
    uint32_t status;
};

void scan();

}

namespace datamodel {

void scan();

}

namespace renderview {

void scan();

}

namespace taskscheduler {

void scan();

}

namespace camera {

using uptr = uintptr_t;

void scan();

}

namespace guiservice {

void scan();

}

namespace lighting {

void scan();

}

namespace userinputservice {

using uptr = uintptr_t;

void scan();

}

namespace services {

using uptr = uintptr_t;

uptr WorkspaceService();
uptr LightingService();
uptr PlayerService();
uptr FriendService();
uptr ReplicatedStorageService();
uptr TeamsService();

}

namespace remote {
void scan();
}

namespace workspace {

using uptr = uintptr_t;

struct Gravity {
    uptr world;
    uptr value;
};

void scan();

}

namespace intvalue {

using uptr = uintptr_t;

void scan();

}

namespace script {

using uptr = uintptr_t;

void scan();

}

namespace humanoid {

using uptr = uintptr_t;

void scan(uptr humanoid);

}

namespace basepart {

using uptr = uintptr_t;

struct Flags {
    uptr offset;
    uint8_t anchored;
    uint8_t collide;
};

struct Primitive {
    uptr field;
    uptr pos;
    uptr size;
};

void scan();

}

namespace visualengine {

using uptr = uintptr_t;

struct Pair {
    uptr dimensions;
    uptr matrix;
    float width;
    float height;
};

void scan();
float width();
float height();

}

namespace rtti {

using uptr = uintptr_t;

std::string name(uptr inst);
uptr complete(uptr inst);
std::optional<intptr_t> offset(uptr inst, const std::string& base);
void clear();

}

namespace dump {

using uptr = uintptr_t;

struct Vec3 {
    float x;
    float y;
    float z;
};

struct Remote {
    std::map<std::string, intptr_t> fields;
    std::map<std::string, std::array<unsigned char, 16>> sigs;
};

extern uptr game;
extern uptr engine;
extern uptr fake;
extern uptr view;
extern int width;
extern int height;
extern std::chrono::steady_clock::time_point started;

std::string version();
std::string appVersion();
[[noreturn]] void couldntFind();
[[noreturn]] void x86Unsupported();
uptr property(const std::string& name, const std::string& owner = {});
uptr number(uptr object, float value, size_t limit = 0x1000); // float
uptr number(uptr object, int value, size_t limit = 0x1000); // int
uptr pointer(uptr object, uptr value, size_t limit = 0x1000);
uptr vector(uptr object, Vec3 value, size_t limit = 0x1000);
uptr string(uptr object, const std::string& value, size_t limit = 0x1000);
void add(const std::string& field, intptr_t value);
void add(const Remote& remote);
intptr_t get(const std::string& field);
void print();
void save(const std::string& path);
std::vector<uptr> matches(uptr inst, const void* value, size_t size, size_t limit, size_t step = 4);
uptr one(const std::vector<uptr>& values);

}

namespace objectvalue {

void scan();

}

namespace x86 {

using uptr = uintptr_t;

struct Segment {
    uptr vmaddr;
    uint64_t vmsize;
    std::string name;
};

struct MachO {
    uptr textStart = 0;
    uptr textEnd = 0;
    bool valid = false;
};

extern MachO macho;

bool commands(const uint8_t* cmds, size_t size, uint32_t ncmds, std::vector<Segment>& out, uptr& preferred);

struct Insn {
    size_t length = 0;
    bool mem = false;
    bool rip = false;
    bool sib = false;
    int64_t disp = 0;
    uint8_t base = 0xff;
    uint8_t reg = 0xff;
    uint8_t modrmRm = 0xff;
    uint8_t mod = 0xff;
    bool twoByte = false;
    uint8_t opcode = 0;
    bool rexW = false;
    bool rexB = false;
    bool operand16 = false;
    bool isConditional = false;
    bool isTrap = false;
    bool isRet = false;
    bool isJmp = false;
    bool isCall = false;
    int64_t relTarget = 0;
    uint64_t imm = 0;
};

bool decode(const uint8_t* p, size_t max, Insn& out);
bool writes(const Insn& in, uint8_t reg);

struct TextChunk {
    uptr start;
    std::vector<uint8_t> bytes;
    size_t owned;
};

struct RipLea {
    uptr address;
    uptr target;
    uint8_t reg;
    size_t chunk;
    size_t offset;
};

const std::vector<TextChunk>& textChunks();
const std::vector<RipLea>& ripLeas();
std::vector<uptr> textStrings(const std::string& wanted);
std::vector<uptr> textReferences(uptr target);
void resetScans();
void resetProperties();

constexpr uint8_t REG_RDI = 7;
constexpr uint8_t REG_RSI = 6;

enum class Step { None, Field };

struct Accessor {
    Step step = Step::None;
    int64_t disp = 0;
    int64_t adjRdi = 0;
    int64_t adjRsi = 0;
    uint8_t thisReg = 0xff;
    bool clean = false;
};

struct Context {
    const uint8_t* object;
    size_t size;
    int64_t thisOffset;
};

Accessor accessor(const uint8_t* buf, size_t size, const Context* context = nullptr);
struct State {
    size_t off = 0;
    std::array<std::optional<int64_t>, 16> pointers{};
};

bool facet(const uint8_t* buf, size_t size, uptr& out);

}

namespace arm64 {

using uptr = uintptr_t;
using Raycast = arch::Raycast;

struct MachO {
    uptr textStart = 0;
    uptr textEnd = 0;
    bool valid = false;
};

extern MachO macho;

bool load(uptr image);
std::vector<uptr> textReferences(uptr target, unsigned reg = 32, unsigned steps = 4, bool same = false);
std::vector<uptr> fields(const std::string& name, const std::string& owner, uptr object);
void log();
void raycast();
dump::Remote remote();
void tasks();
std::optional<uptr> loaded(uptr base);
uptr requireBypass();
uptr friendCache();
renderer::Layout rendererLayout(uptr table, uptr binding);
uptr rendererAlpha(uptr table, uptr queue, std::array<uptr, 2>& materials);
uptr rendererMesh(uptr table);

namespace gov {
void scan();
}

namespace propertymap {
void scan();
}

}

namespace x86 {

using Raycast = arch::Raycast;

bool load(uptr image);
std::vector<uptr> fields(const std::string& name, const std::string& owner, uptr object);
void log();
void raycast();
dump::Remote remote();
void tasks();
std::optional<uptr> loaded(uptr base);
uptr requireBypass();
uptr friendCache();

namespace gov {
void scan();
}

namespace propertymap {
void scan();
}

}

namespace propertymap {

using uptr = uintptr_t;

struct Instruction {
    uptr address;
    x86::Insn in;
};

struct Layout {
    uptr propertyMap = 0;
    uptr name = 0;
    uptr scriptable = 0;
    uptr scriptableBit = 0;
    uptr entries = 0;
    uptr entrySize = 0;
    uptr entryState = 0;
    uptr mask = 0;

    bool operator==(const Layout&) const = default;
};

bool plsValid(uptr object, const Layout& layout);
void add(const Layout& layout);
void scan();

}
