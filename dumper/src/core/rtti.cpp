#include "dm.hpp"
#include <unordered_map>
#include <cxxabi.h>
#include <cstdlib>

namespace rtti {

static std::unordered_map<uptr, std::string> types;

std::string name(uptr object) {
    auto table = memory::read<uptr>(object);
    if (!memory::inImage(table) || table < 16)
        return {};

    auto it = types.find(table);
    if (it != types.end())
        return it->second;

    auto info = memory::read<uptr>(table - 8);
    auto name = memory::read<uptr>(info + 8);
    std::string result;

    if (memory::inImage(name)) {
        auto encoded = memory::rawString(name);
        if (!encoded.empty() && encoded.front() == 'N') {
            int status = 0;
            char* decoded = abi::__cxa_demangle(encoded.c_str(), nullptr, nullptr, &status);
            if (status == 0 && decoded)
                result = decoded;
            std::free(decoded);
        }
    }

    types.emplace(table, result);
    return result;
}

uptr complete(uptr object) {
    auto table = memory::read<uptr>(object);
    auto delta = memory::read<intptr_t>(table - 16);
    if (!memory::inImage(table) || delta > 0 || delta < -0x10000)
        return 0;

    return object + delta;
}

static std::optional<intptr_t> base(uptr info, const std::string& wanted, int depth) {
    if (depth > 8 || !memory::inImage(info))
        return {};
    if (memory::rawString(memory::read<uptr>(info + 8)) == wanted)
        return 0;

    auto single = memory::read<uptr>(info + 0x10);
    if (memory::inImage(single))
        return base(single, wanted, depth + 1);

    auto count = memory::read<uint32_t>(info + 0x14);
    if (count > 64)
        return {};

    for (uint32_t i = 0; i < count; ++i) {
        auto parent = memory::read<uptr>(info + 0x18 + i * 0x10);
        auto flags = memory::read<intptr_t>(info + 0x20 + i * 0x10);
        if (flags & 1)
            continue;
        if (auto value = base(parent, wanted, depth + 1))
            return (flags >> 8) + *value;
    }

    return {};
}

std::optional<intptr_t> offset(uptr object, const std::string& name) {
    auto top = complete(object);
    if (!top)
        return {};

    auto table = memory::read<uptr>(object);
    auto info = memory::read<uptr>(table - 8);
    auto wanted = "N3RBX" + std::to_string(name.size()) + name + "E";
    if (auto value = base(info, wanted, 0))
        return *value + static_cast<intptr_t>(top) - static_cast<intptr_t>(object);
    return {};
}

void clear() {
    types.clear();
}

}
