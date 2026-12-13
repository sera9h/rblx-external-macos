#include "dm.hpp"
#include "call.hpp"
#include <pthread.h>
#include <mach/mach_vm.h>
#include <dlfcn.h>
#include <array>
#include <chrono>
#include <unistd.h>
#if defined(__arm64__)
#include <mach/arm/thread_status.h>
#endif

namespace tasks {

#if defined(__arm64__)
static constexpr size_t size = 98304;
static constexpr size_t code = 81920;
static constexpr size_t end = code + 4096;
#endif

#if defined(__arm64__)

extern "C" const char callStart[] __asm("section$start$__TEXT$__taskarm");
extern "C" const char callEnd[] __asm("section$end$__TEXT$__taskarm");

__attribute__((section("__TEXT,__taskarm,regular,pure_instructions"), noinline, used))
static void copyArm(Function* out, const Function* src) {
    copy(out, src);
}

__attribute__((section("__TEXT,__taskarm,regular,pure_instructions"), noinline, used))
static void moveArm(Function* out, Function* src) {
    move(out, src);
}

__attribute__((section("__TEXT,__taskarm,regular,pure_instructions"), noinline, used))
static void dropArm(Function* fn) {
    if (auto data = drop(fn)) {
        auto self = reinterpret_cast<mach_port_t (*)()>(data->self);
        __atomic_store_n(&data->done, self(), __ATOMIC_RELEASE);
    }
}

__attribute__((section("__TEXT,__taskarm,regular,pure_instructions"), noinline, used, no_stack_protector))
static void runArm(Function* fn) {
    Function active;
    active.data = fn->data;

    if (!active.data)
        return;

    __atomic_fetch_add(&active.data->refs, 1, __ATOMIC_ACQ_REL);
    run(active.data);
    dropArm(&active);
}

__attribute__((section("__TEXT,__taskarm,regular,pure_instructions"), noinline, used))
static void* call(void* ptr) {
    auto data = static_cast<Call*>(ptr);
    auto self = reinterpret_cast<mach_port_t (*)()>(data->self);
    auto sleep = reinterpret_cast<int (*)(useconds_t)>(data->sleep);
    __atomic_store_n(&data->thread, self(), __ATOMIC_RELEASE);

    uint32_t ready = 0;

    while (!(ready = __atomic_load_n(&data->ready, __ATOMIC_ACQUIRE)))
        sleep(1000);

    if (ready != 1)
        return nullptr;

    Function fn;
    fn.data = data;
    fn.table = data->table | 6;
    __atomic_store_n(&data->refs, 1, __ATOMIC_RELEASE);
    data->queued = 1;
    auto submit = reinterpret_cast<void (*)(uintptr_t, Function*, int)>(data->submit);
    submit(data->game, &fn, 1);

    if (fn.table) {
        auto table = reinterpret_cast<const uintptr_t*>(data->table);
        auto drop = reinterpret_cast<void (*)(Function*)>(table[3]);
        drop(&fn);
    }

    while (__atomic_load_n(&data->refs, __ATOMIC_ACQUIRE) && !__atomic_load_n(&data->cancel, __ATOMIC_ACQUIRE))
        sleep(1000);

    return nullptr;
}

#endif

#if defined(__arm64__)
bool sendArm(State& state, Call& args) {
    if (!close(state))
        return false;

    args.self = reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, "mach_thread_self"));
    args.sleep = reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, "usleep"));
    auto create = dlsym(RTLD_DEFAULT, "pthread_create_from_mach_thread");
    auto len = callEnd - callStart;

    if (!args.self || !args.sleep || !create || len <= 0 || len > 4096)
        return false;

    auto task = memory::machTask();

    if (mach_port_mod_refs(mach_task_self(), task, MACH_PORT_RIGHT_SEND, 1) != KERN_SUCCESS)
        return false;

    state.task = task;
    mach_vm_address_t addr = 0;

    if (mach_vm_allocate(task, &addr, size, VM_FLAGS_ANYWHERE) != KERN_SUCCESS) {
        close(state);

        return false;
    }

    state.data = addr;
    args.table = addr + 8192;
    std::array<uintptr_t, 4> table;
    std::array<uintptr_t, 4> fns{
        reinterpret_cast<uintptr_t>(runArm), reinterpret_cast<uintptr_t>(copyArm),
        reinterpret_cast<uintptr_t>(moveArm), reinterpret_cast<uintptr_t>(dropArm)
    };

    for (size_t i = 0; i < fns.size(); ++i)
        table[i] = addr + code + fns[i] - reinterpret_cast<uintptr_t>(callStart);

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    const uint32_t loop = 0x14000000;
    bool ok = memory::write(addr, &args, sizeof(args)) &&
        memory::write(args.table, table.data(), sizeof(table)) &&
        memory::write(addr + 4096, &attr, sizeof(attr)) &&
        memory::write(addr + code, callStart, len) &&
        memory::write(addr + end, &loop, sizeof(loop));
    pthread_attr_destroy(&attr);

    if (!ok || mach_vm_protect(task, addr + code, 16384, false, VM_PROT_READ | VM_PROT_EXECUTE) != KERN_SUCCESS) {
        close(state);

        return false;
    }

    arm_thread_state64_t thread{};
    thread.__x[0] = addr + 2048;
    thread.__x[1] = addr + 4096;
    thread.__x[2] = addr + code + (reinterpret_cast<uintptr_t>(call) - reinterpret_cast<uintptr_t>(callStart));
    thread.__x[3] = addr;
    arm_thread_state64_set_pc_fptr(thread, create);
    arm_thread_state64_set_lr_fptr(thread, reinterpret_cast<void*>(addr + end));
    arm_thread_state64_set_sp(thread, addr + code - 16);

    if (thread_create_running(task, ARM_THREAD_STATE64, reinterpret_cast<thread_state_t>(&thread), ARM_THREAD_STATE64_COUNT, &state.start) != KERN_SUCCESS) {
        close(state);

        return false;
    }

    auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);

    while (std::chrono::steady_clock::now() < until) {
        uint32_t port = 0;
        memory::read(task, addr + offsetof(Call, thread), &port, sizeof(port));

        if (port && !state.thread) {
            mach_msg_type_name_t type = 0;

            if (mach_port_extract_right(task, port, MACH_MSG_TYPE_COPY_SEND, &state.thread, &type) == KERN_SUCCESS)
                signal(state, offsetof(Call, ready), 1);
        }

        if (state.thread && state.start && ended(state)) {
            thread_terminate(state.start);
            mach_port_deallocate(mach_task_self(), state.start);
            state.start = MACH_PORT_NULL;
        }

        if (dead(state.thread) && (!state.start || ended(state))) {
            bool ok = memory::read(task, addr, &args, sizeof(args)) && args.ok;

            if (close(state))
                return ok;
        }

        usleep(1000);
    }

    signal(state, offsetof(Call, cancel), 1);

    if (!state.thread)
        signal(state, offsetof(Call, ready), 2);

    close(state);

    return false;
}

#endif

}
