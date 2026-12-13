#include "dm.hpp"
#include "remote.hpp"

#include <cctype>
#include <vector>
#include <cstdio>

namespace remote::format {

namespace {

constexpr const char* words[] = {
    "and",
    "break",
    "do",
    "else",
    "elseif",
    "end",
    "false",
    "for",
    "function",
    "if",
    "in",
    "local",
    "nil",
    "not",
    "or",
    "repeat",
    "return",
    "then",
    "true",
    "until",
    "while",
};

}

Enums::Enums(uintptr_t base) : base(base) {}

bool isIdent(const std::string& name) {
    bool ident = !name.empty() && (std::isalpha((unsigned char)name[0]) || name[0] == '_');
    for (size_t i = 1; ident && i < name.size(); ++i)
        ident = std::isalnum((unsigned char)name[i]) || name[i] == '_';
    if (ident)
        for (const char* w : words)
            if (name == w)
                return false;
    return ident;
}

std::string Enums::index(const std::string& name) {
    if (isIdent(name))
        return "." + name;

    std::string out = "[\"";
    for (unsigned char c : name) {
        if (c == '\\' || c == '"') {
            out.push_back('\\');
            out.push_back((char)c);
        } else if (c < 32 || c == 127) {
            char e[8];
            std::snprintf(e, sizeof(e), "\\%03u", c);
            out += e;
        } else
            out.push_back((char)c);
    }
    out += "\"]";
    return out;
}

void Enums::registry() {
    if (loaded)
        return;

    loaded = true;

    uintptr_t bounds[2]{};
    if (!memory::read(base + Offsets::RemoteTypes::EnumRegistry, bounds, sizeof(bounds)) || bounds[1] < bounds[0] || (bounds[1] - bounds[0]) % sizeof(uintptr_t) != 0 || bounds[1] - bounds[0] > 8192 * sizeof(uintptr_t))
        return;

    const size_t count = (bounds[1] - bounds[0]) / sizeof(uintptr_t);
    std::vector<uintptr_t> ptrs(count);
    if (!memory::read(bounds[0], ptrs.data(), count * sizeof(uintptr_t)))
        return;

    for (uintptr_t desc : ptrs) {
        if (!memory::valid(desc))
            continue;

        uintptr_t namePtr = 0;
        if (!memory::read(desc + 8, &namePtr, sizeof(namePtr)) || !memory::valid(namePtr))
            continue;

        std::string name = memory::readString(namePtr, 128);
        if (name.empty())
            continue;
        Enum e;
        e.name = std::move(name);
        addresses.emplace(desc, std::move(e));
    }
}

const Enums::Enum* Enums::items(uintptr_t type) {
    registry();
    auto it = addresses.find(type);
    if (it == addresses.end())
        return nullptr;
    auto& e = it->second;
    if (e.loaded)
        return &e;
    e.loaded = true;

    uintptr_t items = 0, lookup = 0;
    uint64_t count = 0, lookupSize = 0;
    if (!memory::read(type + 64, &items, sizeof(items)) || !memory::read(type + 72, &count, sizeof(count)) || !memory::read(type + 96, &lookup, sizeof(lookup)) || !memory::read(type + 104, &lookupSize, sizeof(lookupSize)) || count == 0 || count > 8192 || lookupSize > 8192)
        return &e;

    std::vector<std::string> names((size_t)count);
    for (uint64_t i = 0; i < count; ++i) {
        uintptr_t namePtr = 0;
        if (memory::read(items + i * 56 + 8, &namePtr, sizeof(namePtr)))
            names[(size_t)i] = memory::readString(namePtr, 128);
    }

    if (lookupSize > 0 && memory::valid(lookup)) {
        struct Row {
            int32_t value;
            uint16_t index;
            uint16_t pad;
        };
        std::vector<Row> table((size_t)lookupSize);
        if (memory::read(lookup, table.data(), table.size() * sizeof(Row)))
            for (const auto& row : table)
                if (row.index < count && !names[row.index].empty())
                    e.values.emplace((uint32_t)row.value, names[row.index]);
    } else {
        for (uint64_t i = 0; i < count; ++i)
            if (!names[(size_t)i].empty())
                e.values.emplace((uint32_t)i, names[(size_t)i]);
    }

    return &e;
}

std::string Enums::enumValue(uintptr_t type, uint32_t value) {
    const auto* e = items(type);
    if (!e)
        return {};

    auto it = e->values.find(value);
    if (it == e->values.end())
        return {};
    return "Enum" + index(e->name) + index(it->second);
}

std::string Enums::typeName(uintptr_t type) {
    if (!memory::valid(type))
        return {};

    auto it = names.find(type);
    if (it != names.end())
        return it->second;

    uintptr_t namePtr = 0;
    std::string name;
    if (memory::read(type + 8, &namePtr, sizeof(namePtr)) && memory::valid(namePtr))
        name = memory::readString(namePtr, 128);
    names.emplace(type, name);
    return name;
}

}
