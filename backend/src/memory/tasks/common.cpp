#include "dm.hpp"
#include "call.hpp"
#include <mach/mach_vm.h>
#include <array>
#include <cmath>
#include <cstring>
#if defined(__arm64__)
#include <mach/arm/thread_status.h>
#endif

namespace tasks {

static constexpr size_t size = 98304;
#if defined(__arm64__)
static constexpr size_t code = 81920;
static constexpr size_t end = code + 4096;
#endif

bool dead(mach_port_t thread, task_t task) {
    mach_port_type_t type = 0;

    return thread && mach_port_type(task, thread, &type) == KERN_SUCCESS && (type & MACH_PORT_TYPE_DEAD_NAME);
}

static void release(State& state) {
    if (state.thread)
        mach_port_deallocate(mach_task_self(), state.thread);

    if (state.start)
        mach_port_deallocate(mach_task_self(), state.start);

    if (state.finish)
        mach_port_deallocate(mach_task_self(), state.finish);

    if (state.task)
        mach_port_deallocate(mach_task_self(), state.task);

    state.task = state.thread = state.start = state.finish = MACH_PORT_NULL;
}

bool ended(const State& state, uint64_t* result) {
#if defined(__arm64__)
    arm_thread_state64_t data{};
    mach_msg_type_number_t count = ARM_THREAD_STATE64_COUNT;

    if (thread_get_state(state.start, ARM_THREAD_STATE64, reinterpret_cast<thread_state_t>(&data), &count) != KERN_SUCCESS || arm_thread_state64_get_pc(data) != state.data + end)
        return false;

    if (result)
        *result = data.__x[0];

    return true;
#else
    return false;
#endif
}

bool write(task_t task, uintptr_t addr, const void* data, size_t size) {
    return mach_vm_write(task, addr, reinterpret_cast<vm_offset_t>(data), static_cast<mach_msg_type_number_t>(size)) == KERN_SUCCESS;
}

bool signal(const State& state, size_t field, uint32_t value) {
    return write(state.task, state.data + field, &value, sizeof(value));
}

static bool outside(State& state, uint32_t port) {
    if (dead(port, state.task))
        return true;

    if (!state.finish) {
        mach_msg_type_name_t type = 0;

        if (mach_port_extract_right(state.task, port, MACH_MSG_TYPE_COPY_SEND, &state.finish, &type) != KERN_SUCCESS)
            return false;
    }

    if (dead(state.finish))
        return true;
#if defined(__arm64__)
    arm_thread_state64_t thread{};
    mach_msg_type_number_t count = ARM_THREAD_STATE64_COUNT;

    if (thread_get_state(state.finish, ARM_THREAD_STATE64, reinterpret_cast<thread_state_t>(&thread), &count) != KERN_SUCCESS)
        return false;

    auto pc = arm_thread_state64_get_pc(thread);

    return pc < state.data + code || pc >= state.data + code + 16384;
#else
    return false;
#endif
}

bool close(State& state) {
    if (!state.task)
        return true;

    bool gone = dead(state.task);

    if ((state.start || state.thread) && !gone) {
        uint64_t result = 0;

        if (state.start && !ended(state, &result))
            return false;

        Call args{};

        if (!memory::read(state.task, state.data, &args, sizeof(args)))
            return false;

        if (!args.thread && !result)
            return false;

        if (args.thread) {
            if (!state.thread && !dead(args.thread, state.task)) {
                mach_msg_type_name_t type = 0;
                mach_port_extract_right(state.task, args.thread, MACH_MSG_TYPE_COPY_SEND, &state.thread, &type);
            }

            if (state.start && (state.thread || dead(args.thread, state.task))) {
                thread_terminate(state.start);
                mach_port_deallocate(mach_task_self(), state.start);
                state.start = MACH_PORT_NULL;
            }

            if (!args.ready)
                signal(state, offsetof(Call, ready), 2);

            if (args.refs) {
                signal(state, offsetof(Call, cancel), 1);

                return false;
            }

            if (!dead(state.thread) && !dead(args.thread, state.task))
                return false;

            if (args.queued && (!args.done || !outside(state, args.done)))
                return false;

            if (args.done)
                mach_port_deallocate(state.task, args.done);

            mach_port_deallocate(state.task, args.thread);
        }

        if (state.start)
            thread_terminate(state.start);
    }

    if (state.data && !gone)
        mach_vm_deallocate(state.task, state.data, size);

    release(state);
    state.data = 0;

    return true;
}

State::~State() {
    cancel(x86);
    pollX86(x86);

    if (x86.task)
        mach_port_deallocate(mach_task_self(), x86.task);

    if (!close(*this))
        release(*this);
}

void poll(State& state) {
    close(state);
    pollX86(state.x86);
}


bool executable(uintptr_t addr) {
    auto start = static_cast<mach_vm_address_t>(addr);
    mach_vm_size_t len = 0;
    vm_region_basic_info_data_64_t info{};
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object = MACH_PORT_NULL;
    auto result = mach_vm_region(memory::machTask(), &start, &len, VM_REGION_BASIC_INFO_64,
        reinterpret_cast<vm_region_info_t>(&info), &count, &object);

    if (object)
        mach_port_deallocate(mach_task_self(), object);

    return result == KERN_SUCCESS && addr >= start && addr - start < len && (info.protection & VM_PROT_EXECUTE);
}

bool method(uintptr_t object, const char* name, bool setter, Method& out) {
    auto prop = instance::property(object, name);
    std::array<uintptr_t, 0xc0 / sizeof(uintptr_t)> fields{};

    if (!memory::valid(prop) || !memory::read(prop, fields.data(), sizeof(fields)))
        return false;

    std::vector<Method> found;

    for (auto field : fields) {
        std::array<uintptr_t, 5> data{};

        if (!memory::valid(field) || !memory::read(field, data.data(), sizeof(data)))
            continue;

        if (data[2] || !executable(data[1]) || executable(data[0]))
            continue;

        auto addr = data[1];

        if (setter) {
            if (data[4] || !executable(data[3]))
                continue;

            addr = data[3];
        }

        std::array<uint8_t, 128> bytes{};

        if (!memory::read(addr, bytes.data(), bytes.size()))
            continue;

        if (memory::isX86()) {
            for (size_t i = 0; i + 7 <= bytes.size(); ++i) {
                if (bytes[i] != 0x48 || bytes[i + 1] != 0x81 || bytes[i + 2] != (setter ? 0xc7 : 0xc6))
                    continue;

                int32_t off = 0;
                std::memcpy(&off, bytes.data() + i + 3, sizeof(off));

                if (off < 0 && off >= -0x1000)
                    found.push_back({addr, static_cast<uintptr_t>(-off)});
            }
        } else {
            for (size_t i = 0; i + 4 <= bytes.size(); i += 4) {
                uint32_t op = 0;
                std::memcpy(&op, bytes.data() + i, sizeof(op));

                if ((op & 0xffc003ff) == 0xd1000000) {
                    found.push_back({addr, (op >> 10) & 0xfff});
                    break;
                }
            }
        }
    }

    if (found.size() != 1)
        return false;

    out = found.front();

    return true;
}


bool prepare(Call& data, uintptr_t inst) {
    auto table = memory::read<uintptr_t>(inst);
    intptr_t off = 0;

    if (!memory::valid(table) || !memory::read(table - 2 * sizeof(uintptr_t), &off, sizeof(off)) || off > 0 || off < -0x10000)
        return false;

    data.inst = inst;
    data.game = inst + off;
    data.check = memory::base() + Offsets::DataModel::HasWriteLock;
    data.submit = memory::base() + Offsets::DataModel::SubmitTask;

    return memory::valid(data.game) && executable(data.check) && executable(data.submit);
}

bool hit(const localplayer::Data& player, float height, bool move, Frame& frame) {
    auto* client = api::current();

    if (!client || !memory::valid(player.player) || !std::isfinite(height))
        return false;

    auto mouse = memory::read<uintptr_t>(player.player + Offsets::Player::Mouse);

    if (instance::className(mouse) != "PlayerMouse")
        return false;

    Method hit;

    if (!method(mouse, "Hit", false, hit))
        return false;

    Call data;

    if (!prepare(data, client->game.load()))
        return false;

    data.hit = hit.fn;
    data.mouse = mouse + hit.off;
    data.players = services::PlayerService();
    data.player = player.player;
    data.character = player.character;
    data.root = player.hrp;
    data.parent = Offsets::Instance::Parent;
    data.children = Offsets::Instance::ChildrenStart;
    data.localPlayer = Offsets::Player::LocalPlayer;
    data.model = Offsets::Player::ModelInstance;
    data.mouseAt = Offsets::Player::Mouse;
    data.mouseOff = hit.off;
    data.height = height;

    if (!memory::valid(data.players))
        return false;

    if (move) {
        Method set;

        if (!method(player.hrp, "CFrame", true, set) || !memory::read(player.primitive + Offsets::Primitive::CFrame, &data.frame, sizeof(data.frame)))
            return false;

        for (auto value : data.frame.value) {
            if (!std::isfinite(value))
                return false;
        }

        data.set = set.fn;
        data.part = player.hrp + set.off;
    }

    if (memory::isX86()) {
        if (!sendX86(client->calls.x86, data))
            return false;
    } else {
#if defined(__arm64__)
        if (!sendArm(client->calls, data))
            return false;
#else
        return false;
#endif
    }

    frame = data.frame;

    return true;
}

bool print(int type, const std::string& text) {
    Call data;

    if (!memory::isX86() || !prepare(data, gov::game(memory::base())))
        return false;

    data.print = memory::base() + Offsets::LogService::Print;
    data.type = type;

    if (!executable(data.print))
        return false;

    static thread_local State state;

    return sendX86(state.x86, data, &text);
}

}
