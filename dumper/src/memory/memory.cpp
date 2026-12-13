#include "dm.hpp"
#include <libproc.h>
#include <mach/mach_vm.h>
#include <mach-o/dyld_images.h>
#include <cstring>
#include <array>
#include <limits>
#include <unordered_map>
#include <iostream>

namespace memory {

pid_t pid = 0;
std::vector<Segment> segments;
uptr stringFlag = std::numeric_limits<uptr>::max();
uptr stringLength = std::numeric_limits<uptr>::max();
uptr stringData = std::numeric_limits<uptr>::max();
uptr stringShort = std::numeric_limits<uptr>::max();
static task_t task = MACH_PORT_NULL;
static bool caching = false;
static std::unordered_map<uptr, std::array<uint8_t, 4096>> pages;

void setTask(task_t t) {
    task = t;
}

task_t machTask() {
    return task;
}

bool valid(uptr addr) {
    if (addr <= 0x400000)
        return false;
    if (addr >= 0x7FFFFFFFFFFFFFFF)
        return false;
    if (addr == 0xCCCCCCCCCCCCCCCC)
        return false;

    return true;
}

static bool direct(uptr addr, void* out, size_t size) {
    if (!valid(addr) || task == MACH_PORT_NULL)
        return false;

    mach_vm_size_t got = 0;
    kern_return_t kr = mach_vm_read_overwrite(
        task,
        addr,
        size,
        reinterpret_cast<mach_vm_address_t>(out),
        &got
    );

    return kr == KERN_SUCCESS && got == size;
}

bool read(uptr addr, void* out, size_t size) {
    if (!caching || size > 4096)
        return direct(addr, out, size);
    if (!valid(addr) || addr > UINTPTR_MAX - size)
        return false;

    auto dest = static_cast<uint8_t*>(out);
    while (size) {
        uptr page = addr & ~uptr(4095);
        size_t offset = addr - page;
        size_t n = std::min(size, 4096 - offset);
        auto it = pages.find(page);
        if (it == pages.end()) {
            std::array<uint8_t, 4096> data;
            if (!direct(page, data.data(), data.size()))
                return false;
            if (pages.size() >= 16384)
                pages.clear();
            it = pages.emplace(page, data).first;
        }
        std::memcpy(dest, it->second.data() + offset, n);
        dest += n;
        addr += n;
        size -= n;
    }
    return true;
}

void cache(bool enabled) {
    caching = enabled;
    pages.clear();
}

bool inImage(uptr addr) {
    for (const auto& seg : segments) {
        if (addr >= seg.start && addr - seg.start < seg.size)
            return true;
    }
    return false;
}

std::string readString(uptr addr) {
    if (!valid(addr))
        return {};

    if (stringFlag == std::numeric_limits<uptr>::max() || stringShort == std::numeric_limits<uptr>::max())
        return {};

    uint8_t flag = read<uint8_t>(addr + stringFlag);
    uptr data = addr + stringShort;
    int64_t len = arch::isX86() ? flag >> 1 : flag;

    if (flag & (arch::isX86() ? 1 : 0x80)) {
        if (stringLength == std::numeric_limits<uptr>::max() || stringData == std::numeric_limits<uptr>::max())
            return {};
        data = read<uptr>(addr + stringData);
        len = read<int64_t>(addr + stringLength);
    }

    if (len <= 0 || len > 256)
        return {};
    if (data != addr && !valid(data))
        return {};

    std::string out(static_cast<size_t>(len), '\0');
    if (!read(data, out.data(), static_cast<size_t>(len)))
        return {};

    return out;
}

std::string rawString(uptr addr) {
    std::string out;
    for (size_t i = 0; i < 256; ++i) {
        char c;
        if (!read(addr + i, &c, 1))
            return {};
        if (!c)
            return out;
        if (c < 32 || c > 126)
            return {};
        out += c;
    }
    return {};
}

uptr base() {
    if (task == MACH_PORT_NULL)
        return 0;

    char executable[PROC_PIDPATHINFO_MAXSIZE] = {0};
    if (proc_pidpath(pid, executable, sizeof(executable)) <= 0)
        return 0;

    task_dyld_info_data_t dyld;
    mach_msg_type_number_t count = TASK_DYLD_INFO_COUNT;

    kern_return_t kr = task_info(
        task,
        TASK_DYLD_INFO,
        reinterpret_cast<task_info_t>(&dyld),
        &count
    );

    if (kr != KERN_SUCCESS)
        return 0;

    dyld_all_image_infos all{};
    if (!memory::read(dyld.all_image_info_addr, &all, sizeof(all)))
        return 0;

    for (uint32_t i = 0; i < all.infoArrayCount; ++i) {
        dyld_image_info info{};
        auto at = reinterpret_cast<uptr>(all.infoArray) + i * sizeof(info);
        if (!memory::read(at, &info, sizeof(info)))
            return 0;
        if (memory::rawString(reinterpret_cast<uptr>(info.imageFilePath)) == executable)
            return reinterpret_cast<uptr>(info.imageLoadAddress);
    }

    return 0;
}

bool attach(pid_t wanted) {
    pid_t pids[4096];
    int n = proc_listpids(PROC_ALL_PIDS, 0, pids, sizeof(pids)) / sizeof(pid_t);

    pid = 0;
    for (int i = 0; i < n; i++) {
        char name[256] = {0};
        proc_name(pids[i], name, sizeof(name));

        if (strcmp(name, "RobloxPlayer") == 0 && (!wanted || wanted == pids[i])) {
            pid = pids[i];
            break;
        }
    }

    if (!pid)
        return false;

    task_t t;
    kern_return_t kr = task_for_pid(mach_task_self(), pid, &t);
    if (kr != KERN_SUCCESS)
        return false;

    setTask(t);
    std::cout << "attached\n";

    auto image = base();

    if (!image || !arch::load(image))
        return false;

    std::cout << "dumping...\n";
    return true;
}

void close() {
    cache(false);
    rtti::clear();
    if (task != MACH_PORT_NULL)
        mach_port_deallocate(mach_task_self(), task);

    setTask(MACH_PORT_NULL);
}

}
