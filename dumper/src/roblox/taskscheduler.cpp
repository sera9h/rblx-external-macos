#include "dm.hpp"
#include <algorithm>
#include <cmath>
#include <set>

namespace taskscheduler {

using uptr = uintptr_t;
using Job = std::array<uptr, 3>;

static std::vector<Job> jobs(uptr sched) {
    std::vector<Job> found;

    for (uptr off = 0x50; off < 0x250; off += sizeof(uptr)) {
        auto first = memory::read<uptr>(sched + off);
        auto last = memory::read<uptr>(sched + off + sizeof(uptr));
        if (!memory::valid(first) || last <= first || last - first > 0x10000 || (last - first) % 0x10)
            continue;

        for (uptr pos = first; pos < last; pos += 0x10) {
            auto ptr = memory::read<uptr>(pos);
            if (!memory::valid(ptr))
                continue;

            for (uptr name = 0x10; name < 0x30; ++name) {
                if (memory::readString(ptr + name) == "RenderJob")
                    found.push_back({off, off + sizeof(uptr), name});
            }
        }
    }

    return found;
}

static uptr page(uint32_t op, uptr pc) {
    if ((op & 0x9f000000) != 0x90000000)
        return 0;

    int64_t imm = ((op >> 29) & 3) | (((op >> 5) & 0x7ffff) << 2);
    if (imm & (1 << 20))
        imm -= 1 << 21;

    return (pc & ~uptr(0xfff)) + imm * 0x1000;
}

static uptr armPtr() {
    constexpr char message[] = "Default job arbiter must always be valid";
    std::set<uptr> found;

    for (auto str : text::strings(message)) {
        for (auto xref : arm64::textReferences(str, 32, 4, true)) {
            auto seg = std::find_if(memory::segments.begin(), memory::segments.end(), [&](const auto& value) {
                return value.name == "__TEXT" && xref >= value.start && xref - value.start < value.size;
            });
            if (seg == memory::segments.end())
                continue;

            auto first = xref > seg->start + 0x100 ? xref - 0x100 : seg->start;

            for (auto pos = first; pos < xref; pos += 4) {
                auto op = memory::read<uint32_t>(pos);
                auto addr = page(op, pos);
                if (!addr)
                    continue;

                auto reg = op & 31;
                for (auto next = pos + 4; next <= pos + 16 && next < xref; next += 4) {
                    auto load = memory::read<uint32_t>(next);
                    if ((load & 0xffc003e0) != (0xf9400000 | (reg << 5)))
                        continue;

                    auto slot = addr + ((load >> 10) & 0xfff) * 8;
                    if (jobs(memory::read<uptr>(slot)).size() == 1)
                        found.insert(slot);
                }
            }
        }
    }

    return dump::one({found.begin(), found.end()});
}

static uptr x86Ptr() {
    constexpr char text[] = "Default job arbiter must always be valid";
    std::set<uptr> found;

    for (auto str : x86::textStrings(text)) {
        for (const auto& ref : x86::ripLeas()) {
            if (ref.target != str)
                continue;

            auto first = ref.address - 0x100;
            std::array<uint8_t, 0x100> data{};
            if (!memory::read(first, data.data(), data.size()))
                continue;

            for (size_t pos = 0; pos < data.size();) {
                x86::Insn insn;
                if (!x86::decode(data.data() + pos, data.size() - pos, insn) || !insn.length)
                    break;

                if (insn.mem && insn.rip && !insn.twoByte && insn.opcode == 0x8b) {
                    auto slot = first + pos + insn.length + insn.disp;
                    if (jobs(memory::read<uptr>(slot)).size() == 1)
                        found.insert(slot);
                }

                pos += insn.length;
            }
        }
    }

    return dump::one({found.begin(), found.end()});
}

void scan() {
    auto slot = arch::isX86() ? x86Ptr() : armPtr();
    auto sched = memory::read<uptr>(slot);
    auto found = jobs(sched);
    if (found.size() != 1)
        dump::couldntFind();

    auto job = found.front();
    std::vector<uptr> fps;

    for (uptr off = 0; off < job[0]; off += sizeof(double)) {
        auto step = memory::read<double>(sched + off);
        if (!std::isfinite(step) || step <= 0)
            continue;

        auto rate = 1.0 / step;
        if (rate >= 30 && rate <= 1000 && std::abs(rate - std::round(rate)) < 0.01)
            fps.push_back(off);
    }

    if (fps.empty())
        dump::couldntFind();

    dump::add("TaskScheduler::Pointer", slot - memory::base());
    dump::add("TaskScheduler::JobStart", job[0]);
    dump::add("TaskScheduler::JobEnd", job[1]);
    dump::add("TaskScheduler::JobName", job[2]);
    dump::add("TaskScheduler::MaxFPS", fps.front());
}

}
