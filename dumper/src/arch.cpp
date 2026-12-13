#include "dm.hpp"
#include <mach-o/loader.h>
#include <limits>

namespace arch {

static cpu_type_t cpu = 0;

bool load(uptr image) {
    cpu = 0;
    memory::segments.clear();
    memory::stringFlag = std::numeric_limits<uptr>::max();
    memory::stringLength = std::numeric_limits<uptr>::max();
    memory::stringData = std::numeric_limits<uptr>::max();
    memory::stringShort = std::numeric_limits<uptr>::max();
    mach_header_64 header{};
    if (!memory::read(image, &header, sizeof(header)) || header.magic != MH_MAGIC_64)
        return false;

    if (header.cputype == CPU_TYPE_X86_64) {
        if (!x86::load(image))
            return false;
    } else if (header.cputype == CPU_TYPE_ARM64) {
        if (!arm64::load(image))
            return false;
    } else {
        return false;
    }

    cpu = header.cputype;
    return true;
}

bool isX86() {
    return cpu == CPU_TYPE_X86_64;
}

const char* name() {
    return isX86() ? "x86_64" : "arm64";
}

std::vector<uptr> fields(const std::string& name, const std::string& owner, uptr object) {
    return isX86() ? x86::fields(name, owner, object) : arm64::fields(name, owner, object);
}

void log() {
    if (isX86())
        x86::log();
    else
        arm64::log();
}

void raycast() {
    if (isX86())
        x86::raycast();
    else
        arm64::raycast();
}

void tasks() {
    if (isX86())
        x86::tasks();
    else
        arm64::tasks();
}

std::optional<uptr> loaded(uptr base) {
    return isX86() ? x86::loaded(base) : arm64::loaded(base);
}

uptr requireBypass() {
    return isX86() ? x86::requireBypass() : arm64::requireBypass();
}

}

namespace gov {

void scan() {
    if (arch::isX86())
        x86::gov::scan();
    else
        arm64::gov::scan();
}

}

namespace propertymap {

void scan() {
    if (arch::isX86())
        x86::propertymap::scan();
    else
        arm64::propertymap::scan();
}

}
