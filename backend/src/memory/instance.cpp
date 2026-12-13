#include "dm.hpp"

namespace instance {

uptr parent(uptr inst) {
    if (!memory::valid(inst))
        return 0;

    return memory::read<uptr>(inst + Offsets::Instance::Parent);
}
std::string name(uptr inst) {
    auto base = memory::read<uptr>(inst + Offsets::Instance::NameContainer);
    if (!memory::valid(base))
        return {};

    return memory::readString(base + Offsets::Instance::Name);
}

std::string className(uptr inst) {
    auto descriptor = memory::read<uptr>(inst + Offsets::Instance::ClassDescriptor);
    if (!memory::valid(descriptor))
        return {};

    auto ptr = memory::read<uptr>(descriptor + Offsets::Instance::ClassName);
    if (!memory::valid(ptr))
        return {};

    return memory::readString(ptr);
}

std::vector<uptr> children(uptr inst) {
    return children(inst, 0, 0x200000 / 0x10);
}

std::vector<uptr> children(uptr inst, size_t offset, size_t limit, bool* more) {
    std::vector<uptr> out;
    if (more)
        *more = false;

    auto list = memory::read<uptr>(inst + Offsets::Instance::ChildrenStart);
    if (!memory::valid(list))
        return out;

    auto start = memory::read<uptr>(list);
    auto end = memory::read<uptr>(list + 0x8);

    if (!memory::valid(start) || !memory::valid(end) || end <= start || end - start > 0x200000)
        return out;

    size_t validIndex = 0;
    for (uptr at = start; at < end; at += 0x10) {
        uptr child = memory::read<uptr>(at);
        if (!memory::valid(child))
            continue;
        if (validIndex++ < offset)
            continue;
        if (out.size() == limit) {
            if (more)
                *more = true;
            break;
        }
        out.push_back(child);
    }

    return out;
}

uptr property(uptr inst, const std::string& name, bool* complete) {
    if (complete)
        *complete = false;

    uptr descriptor = 0;
    if (!memory::read(inst + Offsets::Instance::ClassDescriptor, &descriptor, sizeof(descriptor)) || !memory::valid(descriptor))
        return 0;

    auto map = descriptor + Offsets::Instance::PropertyMap;
    uptr entries = 0;
    uint32_t mask = 0;
    if (!memory::read(map + Offsets::PropertyMap::Entries, &entries, sizeof(entries)) || !memory::valid(entries) || !memory::read(map + Offsets::PropertyMap::Mask, &mask, sizeof(mask)) || mask > 0xffff)
        return 0;

    for (uint32_t i = 0; i <= mask; i++) {
        auto entry = entries + i * Offsets::PropertyMap::EntrySize;
        uint32_t state = 0;
        if (!memory::read(entry + Offsets::PropertyMap::EntryState, &state, sizeof(state)))
            return 0;
        if (state)
            continue;

        uptr prop = 0;
        if (!memory::read(entry, &prop, sizeof(prop)))
            return 0;
        if (!prop)
            continue;
        if (!memory::valid(prop))
            return 0;

        uptr propName = 0;
        if (!memory::read(prop + Offsets::Property::Name, &propName, sizeof(propName)) || !memory::valid(propName))
            return 0;
        auto value = memory::readString(propName);
        if (value.empty())
            return 0;
        if (value == name) {
            if (complete)
                *complete = true;
            return prop;
        }
    }

    if (complete)
        *complete = true;
    return 0;
}

static uptr find(uptr inst, const std::string& path, bool byClass) {
    if (!memory::valid(inst))
        return 0;

    uptr cur = inst;
    size_t i = 0;

    while (i < path.size()) {
        auto dot = path.find('.', i);
        auto step = path.substr(i, dot == std::string::npos ? std::string::npos : dot - i);

        if (i != 0 || step != "game") {
            uptr found = 0;
            for (auto child : children(cur)) {
                auto value = byClass ? className(child) : name(child);
                if (value == step) {
                    found = child;
                    break;
                }
            }

            cur = found;
            if (!cur)
                return 0;
        }

        if (dot == std::string::npos)
            break;
        i = dot + 1;
    }

    return cur;
}

// this starts at the instance u give it and searches each part of the path by name
uptr findFirstChild(uptr inst, const std::string& path) {
    return find(inst, path, false);
}

// this starts at game so u can do shit like '("game.Workspace")' and it searches by name
uptr findFirstChild(const std::string& path) {
    auto game = gov::game(memory::base());
    return findFirstChild(game, path);
}

// this starts at the instance u give it and searches each part of the path by class
uptr findFirstChildOfClass(uptr inst, const std::string& path) {
    return find(inst, path, true);
}

// this also starts at game so u can do shit like '("game.Workspace")' and it searches by class
uptr findFirstChildOfClass(const std::string& path) {
    auto game = gov::game(memory::base());
    return findFirstChildOfClass(game, path);
}

}
