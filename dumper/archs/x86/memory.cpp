#include "dm.hpp"
#include <mach-o/loader.h>
#include <cstring>

namespace x86 {

MachO macho;

bool load(uptr image) {
    x86::resetScans();
    mach_header_64 header{};
    if (!memory::read(image, &header, sizeof(header)))
        return false;

    if (header.magic != MH_MAGIC_64 || header.cputype != CPU_TYPE_X86_64)
        return false;
    if (!header.sizeofcmds || header.sizeofcmds > 0x100000)
        return false;

    std::vector<uint8_t> cmds(header.sizeofcmds);
    if (!memory::read(image + sizeof(header), cmds.data(), cmds.size()))
        return false;

    std::vector<x86::Segment> parsed;
    x86::uptr preferred = 0;
    if (!x86::commands(cmds.data(), cmds.size(), header.ncmds, parsed, preferred))
        return false;
    if (!preferred)
        return false;

    macho = {};
    uptr text = 0;
    size_t textSize = 0;
    for (size_t at = 0, n = 0; n < header.ncmds; ++n) {
        if (at + sizeof(load_command) > cmds.size())
            return false;
        load_command cmd;
        std::memcpy(&cmd, cmds.data() + at, sizeof(cmd));
        if (cmd.cmdsize < sizeof(cmd) || cmd.cmdsize > cmds.size() - at)
            return false;
        if (cmd.cmd == LC_SEGMENT_64 && cmd.cmdsize >= sizeof(segment_command_64)) {
            segment_command_64 seg;
            std::memcpy(&seg, cmds.data() + at, sizeof(seg));
            if (seg.nsects > (cmd.cmdsize - sizeof(seg)) / sizeof(section_64))
                return false;
            std::string segName(seg.segname, strnlen(seg.segname, 16));
            if (segName == "__TEXT") {
                for (uint32_t i = 0; i < seg.nsects; ++i) {
                    section_64 sec;
                    std::memcpy(&sec, cmds.data() + at + sizeof(seg) + i * sizeof(sec), sizeof(sec));
                    std::string name(sec.sectname, strnlen(sec.sectname, 16));
                    if (name != "__text")
                        continue;
                    if (text || sec.addr < seg.vmaddr || sec.size > seg.vmsize || sec.addr - seg.vmaddr > seg.vmsize - sec.size)
                        return false;
                    text = sec.addr;
                    textSize = sec.size;
                }
            }
        }
        at += cmd.cmdsize;
    }

    if (text && textSize) {
        macho.textStart = text - preferred;
        macho.textEnd = macho.textStart + textSize;
        macho.valid = true;
    }

    memory::segments.clear();
    for (const auto& seg : parsed) {
        if (seg.vmaddr < preferred || seg.vmaddr - preferred > UINTPTR_MAX - image)
            return false;
        auto start = image + (seg.vmaddr - preferred);
        if (seg.vmsize > UINTPTR_MAX - start)
            return false;
        memory::segments.push_back({start, static_cast<size_t>(seg.vmsize), seg.name});
    }

    return true;
}

}
