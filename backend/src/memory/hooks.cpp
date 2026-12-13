#include "dm.hpp"
#include <mach/mach_vm.h>
#include <cstring>
#if defined(__arm64__)
#include <mach/arm/thread_status.h>
#endif

namespace memory::hooks {

bool write(const Hook& hook, uptr address, const void* data, size_t length) {
    return mach_vm_write(hook.task, address, reinterpret_cast<vm_offset_t>(data), static_cast<mach_msg_type_number_t>(length)) == KERN_SUCCESS;
}

static bool idle(const Hook& hook, size_t offset) {
#if defined(__arm64__)
    uint64_t active = 0;
    if (!memory::read(hook.task, hook.block + page + offset, &active, sizeof(active)) || active)
        return false;

    thread_act_array_t threads = nullptr;
    mach_msg_type_number_t count = 0;
    if (task_threads(hook.task, &threads, &count) != KERN_SUCCESS)
        return false;

    auto inside = [&](uptr address) {
        return address >= hook.block && address - hook.block < page;
    };
    bool ok = true;

    for (mach_msg_type_number_t i = 0; i < count; ++i) {
        arm_thread_state64_t state{};
        mach_msg_type_number_t len = ARM_THREAD_STATE64_COUNT;
        if (thread_get_state(threads[i], ARM_THREAD_STATE64, reinterpret_cast<thread_state_t>(&state), &len) != KERN_SUCCESS) {
            ok = false;
        } else {
            if (inside(arm_thread_state64_get_pc(state)) || inside(arm_thread_state64_get_lr(state)))
                ok = false;
            for (auto value : state.__x)
                if (inside(value))
                    ok = false;
        }
        mach_port_deallocate(mach_task_self(), threads[i]);
    }

    mach_vm_deallocate(mach_task_self(), reinterpret_cast<mach_vm_address_t>(threads), count * sizeof(thread_act_t));
    return ok;
#else
    return false;
#endif
}

bool install(Hook& hook, uptr slot, uptr original, std::vector<uint8_t> code, uint64_t marker, const void* data, size_t length) {
    if (hook.block || code.empty() || code.size() > page || length > page || memory::read<uptr>(slot) != original)
        return false;

    auto task = memory::machTask();
    if (mach_port_mod_refs(mach_task_self(), task, MACH_PORT_RIGHT_SEND, 1) != KERN_SUCCESS)
        return false;

    hook.task = task;
    hook.slot = slot;
    hook.original = original;
    hook.x86 = memory::isX86();
    mach_vm_address_t block = 0;
    if (mach_vm_allocate(task, &block, size, VM_FLAGS_ANYWHERE) != KERN_SUCCESS) {
        mach_port_deallocate(mach_task_self(), task);
        hook = {};
        return false;
    }

    hook.block = block;
    auto address = block + page;
    bool found = false;
    for (size_t i = 0; i + sizeof(marker) <= code.size(); ++i) {
        if (std::memcmp(code.data() + i, &marker, sizeof(marker)))
            continue;
        std::memcpy(code.data() + i, &address, sizeof(address));
        found = true;
    }

    bool ok = found && write(hook, block, code.data(), code.size()) && write(hook, address, data, length) &&
        mach_vm_protect(task, block, page, false, VM_PROT_READ | VM_PROT_EXECUTE) == KERN_SUCCESS;
    if (ok && task_suspend(task) == KERN_SUCCESS) {
        uptr current = 0;
        ok = memory::read(task, slot, &current, sizeof(current)) && current == original &&
            write(hook, slot, &block, sizeof(block));
        task_resume(task);
    } else {
        ok = false;
    }

    if (!ok) {
        mach_vm_deallocate(task, block, size);
        mach_port_deallocate(mach_task_self(), task);
        hook = {};
    }
    return ok;
}

bool remove(Hook& hook, size_t active) {
    if (!hook.block)
        return true;

    if (task_suspend(hook.task) != KERN_SUCCESS) {
        task_basic_info_data_t info{};
        mach_msg_type_number_t count = TASK_BASIC_INFO_COUNT;
        if (task_info(hook.task, TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS)
            return false;
        mach_port_deallocate(mach_task_self(), hook.task);
        hook = {};
        return true;
    }

    uptr current = 0;
    bool ok = memory::read(hook.task, hook.slot, &current, sizeof(current));
    if (ok && current == hook.block) {
        ok = write(hook, hook.slot, &hook.original, sizeof(hook.original));
        current = ok ? hook.original : current;
    }

    if (ok && current != hook.block && current != hook.original) {
        task_resume(hook.task);
        mach_port_deallocate(mach_task_self(), hook.task);
        hook = {};
        return true;
    }

    if (ok && current == hook.original) {
        if (!hook.x86)
            ok = idle(hook, active);
        if (ok)
            ok = mach_vm_deallocate(hook.task, hook.block, size) == KERN_SUCCESS;
    }
    task_resume(hook.task);
    if (!ok)
        return false;

    mach_port_deallocate(mach_task_self(), hook.task);
    hook = {};
    return true;
}

}
