#include "dm.hpp"
#include <dlfcn.h>
#if !defined(__x86_64__)
#include <mach/arm/thread_status.h>
#endif
#include <mach/mach_vm.h>
#include <pthread.h>
#include <unistd.h>

// hi guys. this is a original method inspired by the raycasting method
// i wondered if you could print messages to the console the same way raycasting works so this is how i figured this out


/* print types
output
info
warn
error
*/


#if !defined(__x86_64__)
extern "C" const char printStart[] __asm("section$start$__TEXT$__rbxprint");
extern "C" const char printEnd[] __asm("section$end$__TEXT$__rbxprint");

// this gets copied into roblox keep it self contained thx
__attribute__((section("__TEXT,__rbxprint,regular,pure_instructions"), noinline, used))
static void* print(void* ptr) {
    auto data = static_cast<Data*>(ptr);
    auto self = reinterpret_cast<pthread_t (*)()>(data->self);
    auto detach = reinterpret_cast<int (*)(pthread_t)>(data->detach);
    auto printAddr = reinterpret_cast<void (*)(int, const char*, ...)>(data->printAddr);

    detach(self());
    printAddr(data->type, data->format, reinterpret_cast<const char*>(data->text));
    return nullptr;
}
#endif

// rbxPrint(output, "test") 
int rbxPrint(PrintType type, const std::string& text) {
    if (memory::machTask() == MACH_PORT_NULL) {
        for (const auto& proc : api::robloxProcesses()) {
            if (proc.arch == CPU_TYPE_X86_64 && !proc.ready)
                continue;

            api::Client client(config::parse("{}"));

            if (!client.attach(proc))
                continue;

            api::bind(&client);
            client.game = gov::game(memory::base());
            auto out = rbxPrint(type, text);
            api::bind(nullptr);

            return out;
        }

        return 1;
    }

    if (memory::isX86())
        return tasks::print(type, text) ? 0 : 1;

#if defined(__x86_64__)
    return 1;
#else
    if (text.size() >= 16384 - sizeof(Data))
        return 1;

    auto task = memory::machTask();
    auto base = memory::base();
    if (!base)
        return 1;

    auto printAddr = base + Offsets::LogService::Print;

    auto create = reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, "pthread_create_from_mach_thread"));
    auto self = reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, "pthread_self"));
    auto detach = reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, "pthread_detach"));

    if (!create || !self || !detach)
        return 1;

    mach_vm_address_t data = 0;
    if (mach_vm_allocate(task, &data, 98304, VM_FLAGS_ANYWHERE) != KERN_SUCCESS)
        return 1;

    auto code = data + 81920;
    auto fail = [&] {
        mach_vm_deallocate(task, data, 98304);
        return 1;
    };

    Data args{printAddr, self, detach, type, 0, data + sizeof(Data), "%s"};
    auto length = reinterpret_cast<uintptr_t>(printEnd) - reinterpret_cast<uintptr_t>(printStart);
    const uint32_t loop = 0x14000000;
    if (length == 0 || length > 1024 ||
        !memory::write(data, &args, sizeof(args)) ||
        !memory::write(data + sizeof(Data), text.c_str(), text.size() + 1) ||
        !memory::write(code, printStart, length) ||
        !memory::write(code + 4096, &loop, sizeof(loop)))
        return fail();

    if (mach_vm_protect(task, code, 16384, false, VM_PROT_READ | VM_PROT_EXECUTE) != KERN_SUCCESS)
        return fail();

    arm_thread_state64_t state{};
    state.__x[0] = data + offsetof(Data, thread);
    state.__x[2] = code + (reinterpret_cast<uintptr_t>(print) - reinterpret_cast<uintptr_t>(printStart));
    state.__x[3] = data;
    arm_thread_state64_set_pc_fptr(state, reinterpret_cast<void*>(create));
    arm_thread_state64_set_lr_fptr(state, reinterpret_cast<void*>(code + 4096));
    arm_thread_state64_set_sp(state, data + 81920 - 16);

    thread_act_t thread = MACH_PORT_NULL;
    if (thread_create_running(task, ARM_THREAD_STATE64,
            reinterpret_cast<thread_state_t>(&state), ARM_THREAD_STATE64_COUNT, &thread) != KERN_SUCCESS)
        return fail();

    for (int i = 0; i < 300; i++) {
        arm_thread_state64_t current{};
        mach_msg_type_number_t count = ARM_THREAD_STATE64_COUNT;
        if (thread_get_state(thread, ARM_THREAD_STATE64,
                reinterpret_cast<thread_state_t>(&current), &count) == KERN_SUCCESS &&
            arm_thread_state64_get_pc(current) == code + 4096) {
            thread_terminate(thread);
            break;
        }
        usleep(10000);
    }

    mach_port_deallocate(mach_task_self(), thread);
    mach_vm_deallocate(task, data, 98304);
    return 0;
#endif
}

