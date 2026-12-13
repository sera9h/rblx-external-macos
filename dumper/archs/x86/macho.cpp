#include "dm.hpp"
#include <mach-o/loader.h>
#include <cstring>

namespace x86 {

bool commands(const uint8_t* cmds, size_t size, uint32_t ncmds, std::vector<Segment>& out, uptr& preferred) {
    out.clear();
    preferred = 0;

    if ((!cmds && size) || ncmds > size / sizeof(load_command))
        return false;

    size_t at = 0;
    for (uint32_t n = 0; n < ncmds; ++n) {
        if (size - at < sizeof(load_command))
            return false;

        load_command cmd;
        std::memcpy(&cmd, cmds + at, sizeof(cmd));

        if (cmd.cmdsize < sizeof(cmd) || cmd.cmdsize > size - at)
            return false;

        if (cmd.cmdsize % 8 != 0)
            return false;

        if (cmd.cmd == LC_SEGMENT_64) {
            if (cmd.cmdsize < sizeof(segment_command_64))
                return false;
            segment_command_64 seg;
            std::memcpy(&seg, cmds + at, sizeof(seg));

            if (seg.nsects > (cmd.cmdsize - sizeof(seg)) / sizeof(section_64) || seg.vmsize > UINTPTR_MAX - seg.vmaddr)
                return false;

            auto name = std::string(seg.segname, strnlen(seg.segname, sizeof(seg.segname)));

            if (name == "__TEXT")
                preferred = seg.vmaddr;
            if ((seg.initprot & VM_PROT_READ) && seg.vmsize)
                out.push_back({seg.vmaddr, seg.vmsize, name});
        }

        at += cmd.cmdsize;
    }

    return at == size;
}

}
