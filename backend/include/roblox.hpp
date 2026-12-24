#pragma once

#include "memory.hpp"
#include <vector>
#include <chrono>
#include <mutex>

enum PrintType {
    output,
    info,
    warn,
    error
};

struct Data {
    uintptr_t printAddr;
    uintptr_t self;
    uintptr_t detach;
    PrintType type;
    uintptr_t thread;
    uintptr_t text;
    char format[3];
};

int rbxPrint(PrintType type, const std::string& text);

namespace gov {

using uptr = uintptr_t;

uptr game(uptr base);
std::vector<uptr> players();
uptr character(uptr player);
uptr humanoid(uptr character);

}

namespace datamodel {

using uptr = uintptr_t;

uint64_t gameId(uptr game);
uint64_t placeId(uptr game);

}

namespace teams {

bool color(uintptr_t player, float* out);

}

namespace visual { struct Vec3; }

namespace localplayer {

using uptr = uintptr_t;

struct Data {
    uptr player;
    uptr character;
    uptr humanoid;
    uptr hrp;
    uptr primitive;
    uptr cam;
    uptr gui;
    uptr uis;
};

Data get();
uptr camera();
bool zoom(float& distance);
bool menuIsOpened(bool& open);
bool textboxIsFocused(bool& focused);
bool mouseHit(const Data& player, visual::Vec3& point);
bool teleport(const Data& player, float height);
bool moveTo(const Data& player, const float* frame);

struct Cache {
    Data data{};
    std::chrono::steady_clock::time_point next{};
    std::mutex lock;
};

}

namespace rig {

using uptr = uintptr_t;

enum class Type : int32_t {
    R6,
    R15,
    Unknown
};

Type type(uptr humanoid);
Type infer(uptr model, uptr humanoid); // from the humanoid, or from the body parts when there is none
bool bodyPart(const std::string& name, Type type);
const char* part(const std::string& name, Type type);
const char* const* chain(int index);
uptr head(uptr model); // the head part, also when the game renames it

}

namespace humanoids {

using uptr = uintptr_t;

struct Model {
    uptr inst;
    uptr humanoid;
    rig::Type type;
};

struct Cache {
    std::vector<Model> saved;
    std::mutex lock;
    std::once_flag once;
};

std::vector<Model> models(); // npcs with a humanoid (used by every feature)
std::vector<Model> bots();   // npcs without a humanoid, found only while esp "bots" is on

}

namespace services {

using uptr = uintptr_t;

uptr WorkspaceService();
uptr LightingService();
uptr PlayerService();
uptr FriendService();
uptr ReplicatedStorageService();
uptr TeamsService();
bool isService(const std::string& name);

}

namespace visual {

using uptr = uintptr_t;

struct Vec2 {
    float x;
    float y;
};

struct Vec3 {
    float x;
    float y;
    float z;
};

struct State {
    float matrix[16];
    float width;
    float height;
};

bool state(uptr base, State& out);
bool project(const State& state, const Vec3& world, Vec2& out);
bool unit(Vec3& v);

}

namespace basepart {

using uptr = uintptr_t;

struct Data {
    visual::Vec3 pos;
    visual::Vec3 size;
    float rotation[9];
    float color[3] = {0.75f, 0.78f, 0.82f};
};

bool isaBasePart(const std::string& name);
bool read(uptr part, Data& out, float maxSize = 100);
visual::Vec3 world(const Data& part, const visual::Vec3& point);
visual::Vec3 local(const Data& part, const visual::Vec3& point);
visual::Vec3 localVector(const Data& part, const visual::Vec3& vector);
void localRotation(const Data& base, const Data& part, float* out);
void worldRotation(const Data& base, const Data& part, float* out);

}

namespace instance {

using uptr = uintptr_t;

uptr parent(uptr inst);
std::string name(uptr inst);
std::string className(uptr inst);
std::vector<uptr> children(uptr inst);
std::vector<uptr> children(uptr inst, size_t offset, size_t limit, bool* more = nullptr);
uptr property(uptr inst, const std::string& name, bool* complete = nullptr);
uptr findFirstChild(const std::string& path);
uptr findFirstChild(uptr inst, const std::string& path);
uptr findFirstChildOfClass(const std::string& path);
uptr findFirstChildOfClass(uptr inst, const std::string& path);

}
