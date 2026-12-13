#include "dm.hpp"
#include "remote.hpp"

#include <mach/mach_vm.h>
#include <chrono>
#include <thread>
#include <cstring>

namespace remote::core {

bool check(uintptr_t addr, const uint8_t* want, size_t len) {
    if (!want || len == 0 || len > 64)
        return false;

    uint8_t got[64]{};
    return memory::read(addr, got, len) && std::memcmp(got, want, len) == 0;
}

bool dead(task_t task) {
    task_basic_info_data_t info{};
    mach_msg_type_number_t count = TASK_BASIC_INFO_COUNT;
    return task_info(task, TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) != KERN_SUCCESS;
}

static bool getTungTungTungSahur(task_t task, uintptr_t slot, vm_prot_t& out, mach_vm_address_t& pageOut) {
    mach_vm_address_t region = slot;
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t info{};
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t obj = MACH_PORT_NULL;

    const kern_return_t kr = mach_vm_region(task, &region, &size, VM_REGION_BASIC_INFO_64, reinterpret_cast<vm_region_info_t>(&info), &count, &obj);
    if (obj != MACH_PORT_NULL)
        mach_port_deallocate(mach_task_self(), obj);

    if (kr != KERN_SUCCESS || slot < region || slot + sizeof(uintptr_t) > region + size || !(info.protection & VM_PROT_READ) || !(info.max_protection & VM_PROT_WRITE))
        return false;

    const auto sizePage = static_cast<mach_vm_size_t>(vm_page_size);
    out = info.protection;
    pageOut = static_cast<mach_vm_address_t>(slot & ~(sizePage - 1));
    return true;
}

static bool protect(task_t task, mach_vm_address_t page, vm_prot_t prot) {
    return mach_vm_protect(task, page, vm_page_size, false, prot) == KERN_SUCCESS;
}

bool Hook::install(task_t task, uintptr_t slotPtr, uintptr_t orig, const uint8_t* prologue, size_t len, bool isVtable, std::vector<uint8_t> code, uint64_t marker, const void* data, size_t dataSize, size_t activeOffset) {
    slot = slotPtr;
    original = orig;
    vtable = isVtable;
    active = activeOffset;

    const auto live = memory::read<uintptr_t>(slotPtr);
    if (!check(orig, prologue, len) || live != orig)
        return false;

    if (vtable) {
        if (!getTungTungTungSahur(task, slotPtr, prot, page))
            return false;

        if (!protect(task, page, prot | VM_PROT_WRITE))
            return false;
    }

    const bool ok = memory::hooks::install(hook, slotPtr, orig, std::move(code), marker, data, dataSize);

    if (vtable && !protect(task, page, prot)) {
        if (ok)
            while (!memory::hooks::remove(hook, active) && !dead(task))
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
        while (!protect(task, page, prot) && !dead(task))
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return false;
    }

    if (!ok)
        return false;

    return true;
}

bool Hook::remove(task_t task) {
    if (!hook.block)
        return true;

    bool done = false;
    while (!done) {
        if (dead(task)) {
            memory::hooks::remove(hook, active);
            return true;
        }

        if (vtable && !protect(task, page, prot | VM_PROT_WRITE)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        done = memory::hooks::remove(hook, active);
        if (vtable)
            while (!protect(task, page, prot) && !dead(task))
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (!done)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    return true;
}

}
