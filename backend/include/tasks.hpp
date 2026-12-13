#pragma once

#include "roblox.hpp"
#include <mach-o/loader.h>

namespace tasks {

struct Method {
    uintptr_t fn = 0;
    uintptr_t off = 0;
};

struct Frame {
    float value[12]{};
};

struct Call {
    uintptr_t hit = 0;
    uintptr_t mouse = 0;
    uintptr_t set = 0;
    uintptr_t part = 0;

    uintptr_t self = 0;
    uintptr_t sleep = 0;

    uintptr_t game = 0;
    uintptr_t inst = 0;
    uintptr_t parent = 0;
    uintptr_t submit = 0;
    uintptr_t check = 0;
    uintptr_t table = 0;

    uintptr_t players = 0;
    uintptr_t player = 0;
    uintptr_t character = 0;
    uintptr_t root = 0;

    uintptr_t localPlayer = 0;
    uintptr_t model = 0;
    uintptr_t children = 0;
    uintptr_t mouseAt = 0;
    uintptr_t mouseOff = 0;

    uint32_t thread = 0;
    uint32_t ready = 0;
    uint32_t ok = 0;
    uint32_t refs = 0;
    uint32_t queued = 0;
    uint32_t done = 0;
    uint32_t cancel = 0;
    uint32_t locked = 0;

    float height = 0;

    uintptr_t finish = 0;
    uintptr_t print = 0;
    uintptr_t text = 0;

    uint32_t pending = 1;
    int type = 0;
    char format[3] = {'%', 's', 0};

    Frame frame;
};

struct Function {
    Call* data = nullptr;
    uintptr_t spare[2]{};
    uintptr_t table = 0;
};

struct Entry {
    Function fn;
    Function spare;
    uint8_t state = 1;
    uint8_t pad[7]{};
    double time = 0;
};

struct Queue {
    uintptr_t data = 0;
    uintptr_t size = 0;
    uintptr_t start = 0;
    uintptr_t count = 0;
    uint8_t lock = 0;
};

struct X86 {
    task_t task = MACH_PORT_NULL;
    uintptr_t data = 0;

    pid_t pid = 0;
    uintptr_t image = 0;
    uintptr_t job = 0;
    uintptr_t queue = 0;

    uintptr_t finish = 0;
};

struct State {
    task_t task = MACH_PORT_NULL;
    thread_act_t thread = MACH_PORT_NULL;
    thread_act_t start = MACH_PORT_NULL;
    thread_act_t finish = MACH_PORT_NULL;
    uintptr_t data = 0;

    X86 x86;

    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    ~State();
};

struct Image {
    uintptr_t base = 0;
    std::vector<section_64> sects;
};

bool image(const std::vector<uint8_t>& cmds, uint32_t count, Image& out);
bool dead(mach_port_t thread, task_t task = mach_task_self());
bool write(task_t task, uintptr_t addr, const void* data, size_t size);
bool executable(uintptr_t addr);
bool prepare(Call& data, uintptr_t inst);
bool method(uintptr_t object, const char* name, bool setter, Method& out);

bool hit(const localplayer::Data& player, float height, bool move, Frame& frame);
bool print(int type, const std::string& text);
bool sendX86(X86& state, Call& data, const std::string* text = nullptr);

void poll(State& state);
void pollX86(X86& state);
void cancel(X86& state);
void clear(X86& state);

}
