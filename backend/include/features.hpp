#pragma once
#include <chrono>

#include "roblox.hpp"
#include <array>
#include <map>

namespace features {

enum class Name { Esp, Aimbot, Triggerbot, Fly, Freecam, Infjump, Noclip };

bool on(Name name);
void start();
void update();

}

namespace input {

inline constexpr int64_t clickEvent = 0x4e6f78;

bool key(int code);
bool key(const std::vector<int>& codes);
bool held(int code);
bool tap(int code);
bool button(int code);
bool button(const std::vector<int>& codes);
bool pressed(int code);
pid_t take(int code);
bool focused();
bool flyFocused();
void update();
bool position(const visual::State& state, visual::Vec2& point);
bool move(const visual::State& state, const visual::Vec2& point);
bool nudge(float dx, float dy); // relative mouse movement, for games that lock the mouse

}

namespace clicktp {

bool set();
void run();

}

namespace tptoplayer {

enum class Result { Done, Missing, Unavailable, Failed };

Result set(const std::string& username);

}

namespace hitboxexpander {

struct Saved {
    uintptr_t inst;
    visual::Vec3 base;
    visual::Vec3 applied;
};

int run(bool background = false);

}

namespace humanoid {

int run(bool background = false);

}

namespace walkspeed {

using uptr = uintptr_t;

float get(uptr inst);
bool set(uptr inst, float speed);
void run(uptr inst);

}

namespace jumppower {

float get(uintptr_t inst);
bool set(uintptr_t inst, float value);
void run(uintptr_t inst);

}

namespace jumpheight {

float get(uintptr_t inst);
bool set(uintptr_t inst, float value);
void run(uintptr_t inst);

}

namespace usejumppower {

bool get(uintptr_t inst);
bool set(uintptr_t inst, bool value);
void run(uintptr_t inst);

}

namespace velocityspeed {

using uptr = uintptr_t;

bool set(float x, float z, float speed);
int run(bool background = false);

}

namespace esp {

using uptr = uintptr_t;

struct Rect {
    float x = 0;
    float y = 0;
    float width = 0;
    float height = 0;
};

struct Frame {
    std::string name;
    Rect box;
    std::vector<std::pair<visual::Vec2, visual::Vec2>> bones;
    visual::Vec2 corners[8]{};
    bool box3d = false;
    visual::Vec2 tracer[2]{};
    bool hasTracer = false;
    visual::Vec2 head{};
    float headRadius = 0;
    bool hasHead = false;
    float health = 0;
    float maxHealth = 0;
    float width = 0;
    float height = 0;
    float color[3] = {0.949f, 0.953f, 0.953f};
    bool visible = false;

    // world-space geometry, re-projected at draw time
    std::vector<visual::Vec3> hull;                               // points whose screen bounds are the 2D box
    visual::Vec3 corners3[8]{};
    bool box3dWorld = false;
    std::vector<std::pair<visual::Vec3, visual::Vec3>> bones3;
    visual::Vec3 tracerFrom{};
    visual::Vec3 tracerTo{};
    bool tracerWorld = false;
    visual::Vec3 head3{};
    float headSize3 = 0;
    bool headWorld = false;
    uintptr_t owner = 0;  // character this frame was built from
    bool gone = false;    // dead / no character: don't keep showing the last box
};

bool partBox(const basepart::Data& part, const visual::State& state, Rect& out);
void corners(const basepart::Data& part, std::vector<visual::Vec3>& out);
bool reproject(Frame& frame, const visual::State& state);
void addBox(Rect& out, const Rect& box, bool& first);
std::vector<Frame> frames(uptr base);

struct Frames {
    std::vector<Frame> frames;
    float width = 0;
    float height = 0;
};

namespace stabilizer {
struct Pose {
    uintptr_t character = 0;
    uintptr_t humanoid = 0;
    uintptr_t hrp = 0;
    std::vector<basepart::Data> parts;
    visual::Vec3 hrpPos;
    float idleTime = 0; // seconds the hrp has been still
    std::chrono::steady_clock::time_point last{}; // last update, for frame-rate independent timing
    bool ready = false;
};
}

}

namespace radar {

struct Point {
    float x = 0;
    float y = 0;
};

struct Blip {
    Point at;
    float depth = 0;
    float height = 0;
    float color[3] = {1, 1, 1};
    bool local = false;
    bool onRadar = false;
};

struct Box {
    Point corners[8]{};
    float cornerDepth[8]{};
    bool cornerOk[8]{};
    float color[3] = {0.55f, 0.85f, 1.0f};
    float team[3] = {1, 1, 1};
    float depth = 0;
    bool onRadar = false;
    bool fill = false;
    bool roof = false;
    bool fade = false;
};

struct Snapshot {
    float width = 0;
    float height = 0;
    float zoom = 1;
    float yaw = 0;
    float pitch = 0;
    bool orbiting = false;
    std::vector<Blip> blips;
    std::vector<Box> boxes;
    std::vector<Box> players;
};

Snapshot update(uintptr_t base);
float zoom();
void setZoom(float value);
void pinch(float magnification);
bool orbit();
void setOrbit(bool on);
void drag(float dx, float dy);
bool isDragging();
void setDragging(bool on);

}

namespace overlay {

int run(bool background = false);

}

namespace camera {

using uptr = uintptr_t;

bool aim(uptr cam, const visual::Vec3& point, float alpha = 1.0f); // alpha: fraction of the turn to do now (1 = snap)

}

namespace freecam {

using uptr = uintptr_t;

struct Smooth {
    visual::Vec3 pos{};
    visual::Vec3 velocity{};

    static void axis(float seconds, float goal, float& pos, float& velocity);
    visual::Vec3 update(float seconds, visual::Vec3 goal);
    void reset();
};

struct Saved {
    uptr player = 0;
    uptr humanoid = 0;
    uptr primitive = 0;
    uptr camera = 0;
    std::array<float, 12> frame{};
    visual::Vec3 offset{};
    float min = 0;
    float max = 0;
    float zoom = 0;
    float speed = 0;
    float check = 0;
    float power = 0;
    float height = 0;
    bool rotate = false;
    bool state = false;
    uint64_t epoch = 0;
    std::map<uptr, float> parts;
    std::chrono::steady_clock::time_point next{};
};

void reset();
bool update(float x, float y, float z, float sec);
int run(bool background = false);

}

namespace infjump {

int run(bool background = false);

}

namespace noclip {

int run(bool background = false);

}

namespace desync {

struct Patch {
    uintptr_t addr = 0;
    int32_t original = 0;
    bool saved = false;
};

int run(bool background = false);

}

namespace chams {

struct Layer {
    uint8_t fill{};
    uint32_t flags{};
    uint32_t param{};
    uint32_t flags2{};
    uint32_t color{};
};

int run(bool background = false);
void ghost(uintptr_t layer, uint32_t param);
void wire(uintptr_t layer, uint32_t param);

}

namespace workspace {

uintptr_t lighting();
int run(bool background = false);

}

namespace gravity {

float get();
bool set(float value);
void run();

}

namespace fullbright {

void run();

}

namespace fov {

void run();

}

namespace nofog {

void run();

}

namespace unlockedcamerazoom {

void run();

}

namespace spectate {

struct Saved {
    uintptr_t game = 0;
    uintptr_t camera = 0;
    uintptr_t subject = 0;
    uintptr_t original = 0;
    bool humanoid = false;
    std::string username;
};

void run();

}

namespace aimbot {

using uptr = uintptr_t;

bool pick(uptr& target, const visual::State& state, const visual::Vec2& center, visual::Vec3& point);
float distance(const visual::Vec3& a, const visual::Vec3& b);
float rank(float screenDistance, float playerDistance, const visual::State& state);
bool cameraMode(uptr base, uptr& target);
bool mouseMode(uptr base, uptr& target);
bool relativeMode(uptr base, uptr& target);
bool silentMode(uptr base, uptr& target);
bool silent();
bool held(); // trigger held, or always on
void silentPause();
bool silentReset();
bool codeArm(std::vector<uint8_t>& code);
bool codeX86(std::vector<uint8_t>& code);

struct Ray {
    uptr fn = 0;
    uint64_t active = 0;
    uint32_t on = 0;
    uint32_t seq = 0;
    visual::Vec3 point{};
    float pad = 0;
    visual::Vec3 origin{};
    float radius = 256;
    uint64_t hits = 0;
};

struct Silent {
    memory::Hook hook;
    uint64_t epoch = 0;
    uint32_t seq = 0;
};

int run(bool background = false);

}

namespace wallcheck {

bool visible(const visual::Vec3& origin, const visual::Vec3& target);
bool ready();
int run(bool background = false);

}

namespace checks {

enum class FriendStatus : uint32_t {
    LocalPlayer,
    NotFriends,
    Friends,
    PendingFriendRequest,
    IncomingFriendRequest
};

struct FriendNode {
    uintptr_t prev;
    uintptr_t next;
    int64_t userId;
    int64_t otherId;
    uint32_t status;
};

bool alive(uintptr_t humanoid);
bool sameTeam(uintptr_t player, uintptr_t local);
FriendStatus friendStatus(uintptr_t player, uintptr_t local);
bool friends(uintptr_t player, uintptr_t local);
bool whitelisted(uintptr_t player, const std::vector<std::string>& list);
bool skip(uintptr_t player, uintptr_t local, const std::vector<std::string>& list, bool friendcheck);

}

namespace triggerbot {

uintptr_t target(uintptr_t base);
int delay();
int reactionTime();
int run(bool background = false);

}

namespace fly {

using uptr = uintptr_t;

struct Saved {
    uptr humanoid = 0;
    uptr primitive = 0;
    uptr world = 0;
    uint64_t epoch = 0;
    float y = 0;
    float gravity = 0;
    bool platform = false;
    bool rotate = false;
    bool moving = false;
    bool lift = false;
};

void reset();
bool update();
int run(bool background = false);

}
