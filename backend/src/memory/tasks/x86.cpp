#include "dm.hpp"
#include "call.hpp"
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach/mach_vm.h>
#include <libkern/OSByteOrder.h>
#include <fstream>
#include <array>
#include <cstring>
#include <chrono>
#include <unistd.h>
#include <algorithm>

namespace tasks {

static constexpr size_t size = 32768;

#if defined(__x86_64__)
extern "C" __attribute__((section("__TEXT,__taskx86,regular,pure_instructions"), noinline, used))
void runX86(Function* fn) {
    run(fn->data);
}

extern "C" __attribute__((section("__TEXT,__taskcopy,regular,pure_instructions"), noinline, used))
void copyX86(Function* out, const Function* src) {
    copy(out, src);
}

extern "C" __attribute__((section("__TEXT,__taskmove,regular,pure_instructions"), noinline, used))
void moveX86(Function* out, Function* src) {
    move(out, src);
}

extern "C" __attribute__((section("__TEXT,__taskdrop,regular,pure_instructions"), noinline, used))
void dropX86(Function* fn) {
    if (auto data = drop(fn)) {
        auto finish = reinterpret_cast<void (*)(Function*)>(data->finish);
        [[clang::musttail]] return finish(reinterpret_cast<Function*>(&data->pending));
    }
}
#endif

bool image(const std::vector<uint8_t>& cmds, uint32_t count, Image& out) {
    out = {};
    size_t at = 0;

    for (uint32_t i = 0; i < count; ++i) {
        if (at + sizeof(load_command) > cmds.size())
            return false;

        auto cmd = reinterpret_cast<const load_command*>(cmds.data() + at);

        if (cmd->cmdsize < sizeof(load_command) || cmd->cmdsize > cmds.size() - at)
            return false;

        if (cmd->cmd == LC_SEGMENT_64) {
            if (cmd->cmdsize < sizeof(segment_command_64))
                return false;

            auto seg = reinterpret_cast<const segment_command_64*>(cmd);

            if (seg->nsects > (cmd->cmdsize - sizeof(*seg)) / sizeof(section_64))
                return false;

            if (!seg->fileoff && seg->filesize)
                out.base = seg->vmaddr;

            auto sects = reinterpret_cast<const section_64*>(seg + 1);
            out.sects.insert(out.sects.end(), sects, sects + seg->nsects);
        }

        at += cmd->cmdsize;
    }

    return at == cmds.size() && !out.sects.empty();
}

static bool loadCode(std::vector<uint8_t>& out) {
    uint32_t len = 0;
    _NSGetExecutablePath(nullptr, &len);

    if (!len)
        return false;

    std::vector<char> path(len);

    if (_NSGetExecutablePath(path.data(), &len))
        return false;

    std::ifstream file(path.data(), std::ios::binary);
    fat_header fat{};

    if (!file.read(reinterpret_cast<char*>(&fat), sizeof(fat)) || OSSwapBigToHostInt32(fat.magic) != FAT_MAGIC)
        return false;

    auto count = OSSwapBigToHostInt32(fat.nfat_arch);

    if (!count || count > 32)
        return false;

    uint32_t off = 0;

    for (uint32_t i = 0; i < count; ++i) {
        fat_arch arch{};

        if (!file.read(reinterpret_cast<char*>(&arch), sizeof(arch)))
            return false;

        if (OSSwapBigToHostInt32(arch.cputype) == CPU_TYPE_X86_64)
            off = OSSwapBigToHostInt32(arch.offset);
    }

    if (!off)
        return false;

    file.seekg(off);
    mach_header_64 header{};

    if (!file.read(reinterpret_cast<char*>(&header), sizeof(header)) || header.magic != MH_MAGIC_64 || header.cputype != CPU_TYPE_X86_64 || header.sizeofcmds > 0x100000)
        return false;

    std::vector<uint8_t> cmds(header.sizeofcmds);

    if (!file.read(reinterpret_cast<char*>(cmds.data()), cmds.size()))
        return false;

    Image img;

    if (!image(cmds, header.ncmds, img))
        return false;

    const std::array names{"__taskx86", "__taskcopy", "__taskmove", "__taskdrop"};
    std::array<bool, 4> found{};
    out.assign(8192, 0);

    for (const auto& sect : img.sects) {
        for (size_t i = 0; i < names.size(); ++i) {
            if (std::strncmp(sect.sectname, names[i], 16))
                continue;

            if (found[i] || !sect.size || sect.size > 2048)
                return false;

            file.seekg(static_cast<uint64_t>(off) + sect.offset);

            if (!file.read(reinterpret_cast<char*>(out.data() + i * 2048), sect.size))
                return false;

            found[i] = true;
        }
    }

    return std::all_of(found.begin(), found.end(), [](bool value) { return value; });
}

static const auto bytes = [] {
    std::vector<uint8_t> data;

    if (!loadCode(data))
        data.clear();

    return data;
}();

static bool layout(uintptr_t& job, uintptr_t& queue, uintptr_t& finish) {
    auto base = memory::base();
    auto submit = base + X86Offsets::DataModel::SubmitTask;
    std::array<uint8_t, 160> bytes{};

    if (!memory::read(submit, bytes.data(), bytes.size()))
        return false;

    unsigned count = 0;

    for (size_t i = 0; i + 5 <= bytes.size(); ++i) {
        if (bytes[i] != 0xe8)
            continue;

        int32_t rel = 0;
        std::memcpy(&rel, bytes.data() + i + 1, sizeof(rel));
        auto addr = submit + i + 5 + rel;
        std::array<uint8_t, 128> body{};

        if (!executable(addr) || !memory::read(addr, body.data(), body.size()))
            continue;

        uint32_t lock = 0, jobs = 0, tasks = 0;

        for (size_t j = 0; j + 7 <= body.size(); ++j) {
            if (body[j] != 0x48)
                continue;

            if (body[j + 1] == 0x8d && body[j + 2] == 0x9f)
                std::memcpy(&lock, body.data() + j + 3, 4);

            if (body[j + 1] == 0x81 && body[j + 2] == 0xc6)
                std::memcpy(&jobs, body.data() + j + 3, 4);

            if (body[j + 1] == 0x81 && body[j + 2] == 0xc7)
                std::memcpy(&tasks, body.data() + j + 3, 4);
        }

        if (lock && jobs == lock + 8 && tasks >= 0x100 && tasks < 0x1000) {
            job = jobs + 16;
            queue = tasks;
            ++count;
        }
    }

    if (count != 1)
        return false;

    mach_header_64 header{};

    if (!memory::read(base, &header, sizeof(header)) || header.magic != MH_MAGIC_64 || header.sizeofcmds > 0x100000)
        return false;

    std::vector<uint8_t> cmds(header.sizeofcmds);

    if (!memory::read(base + sizeof(header), cmds.data(), cmds.size()))
        return false;

    Image img;

    if (!image(cmds, header.ncmds, img))
        return false;

    const std::array<uint8_t, 7> op{0xc7, 0x07, 0, 0, 0, 0, 0xc3};
    count = 0;

    for (const auto& sect : img.sects) {
        if (std::strncmp(sect.sectname, "__text", 16))
            continue;

        auto start = base + sect.addr - img.base;

        for (uint64_t pos = 0; pos < sect.size; pos += 0x10000) {
            auto size = std::min<uint64_t>(0x10000 + op.size() - 1, sect.size - pos);
            std::vector<uint8_t> text(size);

            if (!memory::read(start + pos, text.data(), text.size()))
                return false;

            auto at = text.begin();

            while ((at = std::search(at, text.end(), op.begin(), op.end())) != text.end()) {
                if (at - text.begin() >= 0x10000)
                    break;

                finish = start + pos + (at - text.begin());
                ++count;
                ++at;
            }
        }
    }

    return count == 1;
}

void clear(X86& state) {
    if (state.data)
        mach_vm_deallocate(state.task, state.data, size);

    if (state.task)
        mach_port_deallocate(mach_task_self(), state.task);

    state.task = MACH_PORT_NULL;
    state.data = 0;
}

void cancel(X86& state) {
    if (state.task && state.data) {
        uint32_t value = 1;
        write(state.task, state.data + offsetof(Call, cancel), &value, sizeof(value));
    }
}

void pollX86(X86& state) {
    if (!state.data || !state.task)
        return;

    Call data{};

    if (!memory::read(state.task, state.data, &data, sizeof(data))) {
        if (!dead(state.task))
            return;

        clear(state);

        return;
    }

    if (data.pending)
        return;

    clear(state);
}

bool sendX86(X86& state, Call& data, const std::string* text) {
    pollX86(state);

    if (state.data || (text && text->size() >= 16384 - 1024))
        return false;

    if (state.pid != memory::machPid() || state.image != memory::base()) {
        state.job = state.queue = state.finish = 0;

        if (!layout(state.job, state.queue, state.finish))
            return false;

        state.pid = memory::machPid();
        state.image = memory::base();
    }

    data.finish = state.finish;
    data.refs = 1;

    if (bytes.empty())
        return false;

    auto task = memory::machTask();

    if (mach_port_mod_refs(mach_task_self(), task, MACH_PORT_RIGHT_SEND, 1) != KERN_SUCCESS)
        return false;

    state.task = task;
    mach_vm_address_t block = 0;

    if (mach_vm_allocate(task, &block, size, VM_FLAGS_ANYWHERE) != KERN_SUCCESS) {
        clear(state);

        return false;
    }

    state.data = block;
    static_assert(sizeof(Call) <= 512);
    auto fn = block + 16384;
    auto table = block + 512;

    if (text)
        data.text = block + 1024;

    const std::array<uintptr_t, 4> fns{fn, fn + 2048, fn + 4096, fn + 6144};

    if (!write(task, block, &data, sizeof(data)) || !write(task, table, fns.data(), sizeof(fns)) || (text && !write(task, data.text, text->c_str(), text->size() + 1)) || !write(task, fn, bytes.data(), bytes.size()) || mach_vm_protect(task, fn, 16384, false, VM_PROT_READ | VM_PROT_EXECUTE) != KERN_SUCCESS) {
        clear(state);

        return false;
    }

    Entry entry;
    static_assert(sizeof(entry) == 0x50);
    entry.fn.data = reinterpret_cast<Call*>(block);
    entry.fn.table = table | 6;
    bool added = false;

    for (int i = 0; i < 20 && !added; ++i) {
        if (task_suspend(task) != KERN_SUCCESS)
            break;

        auto job = memory::read<uintptr_t>(data.game + state.job);
        Queue queue{};
        auto addr = job + state.queue;
        bool valid = gov::game(memory::base()) == data.inst && memory::valid(job) &&
            memory::read(addr, &queue, sizeof(queue)) && !queue.lock && memory::valid(queue.data) &&
            queue.size && queue.size < 100000 && queue.start < queue.size && queue.count < queue.size;

        if (valid) {
            auto slot = queue.data + ((queue.start + queue.count) % queue.size) * sizeof(entry);
            Entry old;
            auto count = queue.count + 1;

            if (memory::read(slot, &old, sizeof(old)) && write(task, slot, &entry, sizeof(entry))) {
                added = write(task, addr + offsetof(Queue, count), &count, sizeof(count));

                if (!added)
                    write(task, slot, &old, sizeof(old));
            }
        }

        task_resume(task);

        if (!added)
            usleep(1000);
    }

    if (!added) {
        clear(state);

        return false;
    }

    auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);

    while (std::chrono::steady_clock::now() < until) {
        if (memory::read(task, block, &data, sizeof(data)) && !data.pending) {
            pollX86(state);

            return data.ok;
        }

        usleep(1000);
    }

    cancel(state);
    pollX86(state);

    return false;
}

}
