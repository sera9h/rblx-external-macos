#include "dm.hpp"
#include <algorithm>
#include <limits>
#include <unordered_set>

namespace instance {

Layout layout;

static uptr nameString(uptr inst) {
    auto base = memory::read<uptr>(inst + layout.nameBase);
    if (!memory::valid(base))
        return 0;

    return base + layout.name;
}

static uptr classString(uptr inst) {
    auto desc = memory::read<uptr>(inst + layout.descriptor);
    if (!memory::valid(desc))
        return 0;

    return memory::read<uptr>(desc + layout.className);
}

std::string name(uptr inst) {
    return memory::readString(nameString(inst));
}

std::string className(uptr inst) {
    return memory::readString(classString(inst));
}

std::vector<uptr> children(uptr inst) {
    std::vector<uptr> out;

    auto list = memory::read<uptr>(inst + layout.children);
    auto start = memory::read<uptr>(list);
    auto end = memory::read<uptr>(list + 0x8);

    if (!memory::valid(start))
        return out;
    if (end < start)
        return out;

    auto bytes = end - start;
    if (bytes > 0x200000 || bytes % 16)
        return out;

    for (uptr at = start; at < end; at += 0x10) {
        auto child = memory::read<uptr>(at);
        if (memory::valid(child))
            out.push_back(child);
    }

    return out;
}

uptr findFirstChild(uptr inst, const std::string& wanted) {
    std::vector<uptr> found;

    for (auto ptr : children(inst)) {
        if (name(ptr) == wanted)
            found.push_back(ptr);
    }

    return dump::one(found);
}

uptr findFirstChildOfClass(const std::string& path) {
    uptr cur = dump::game;
    size_t i = 0;

    while (i < path.size()) {
        auto dot = path.find('.', i);
        auto step = path.substr(i, dot == std::string::npos ? std::string::npos : dot - i);

        if (i != 0 || step != "game") {
            auto parent = cur;
            cur = 0;
            for (auto child : children(parent)) {
                if (className(child) == step) {
                    cur = child;
                    break;
                }
            }

            if (!cur)
                return 0;
        }

        if (dot == std::string::npos)
            break;
        i = dot + 1;
    }

    return cur;
}

// this starts at game so u can do shit like '("game.Workspace")'
uptr walk(const std::string& path) {
    return walk(dump::game, path);
}

// this starts at whatever instance u give it like for example '(character, "HumanoidRootPart")'
uptr walk(uptr inst, const std::string& path) {
    if (!memory::valid(inst))
        return 0;

    uptr cur = inst;
    size_t i = 0;

    while (i < path.size()) {
        auto dot = path.find('.', i);
        auto step = path.substr(i, dot == std::string::npos ? std::string::npos : dot - i);

        if (step.empty())
            dump::couldntFind();

        if (i != 0 || step != "game")
            cur = findFirstChild(cur, step);

        if (dot == std::string::npos)
            break;
        i = dot + 1;
        if (i == path.size())
            dump::couldntFind();
    }

    return cur;
}

static void findStringFlag() {
    std::vector<std::pair<uptr, std::string>> strings;
    auto gameName = nameString(dump::game);
    auto gameClass = classString(dump::game);
    std::vector<uptr> starts;
    for (uptr off = 0; off < 0x40; ++off) {
        auto name = memory::rawString(gameName + off);
        auto type = memory::rawString(gameClass + off);
        if (name == "Ugc" && type == "DataModel")
            starts.push_back(off);
    }
    memory::stringShort = dump::one(starts);
    auto name = memory::rawString(gameName + memory::stringShort);
    auto type = memory::rawString(gameClass + memory::stringShort);

    if (name == "Ugc")
        strings.emplace_back(gameName, name);
    if (type == "DataModel")
        strings.emplace_back(gameClass, type);

    if (strings.size() != 2)
        dump::couldntFind();

    std::vector<uptr> found;
    for (uptr off = 0; off < 0x40; ++off) {
        bool match = true;
        for (const auto& [addr, value] : strings)
            match &= memory::read<uint8_t>(addr + off) == (arch::isX86() ? value.size() << 1 : value.size());
        if (match)
            found.push_back(off);
    }

    memory::stringFlag = dump::one(found);
    if (!arch::isX86())
        memory::stringData = memory::stringShort;
}

static void addString(std::vector<uptr>& strings, uptr addr) {
    if (!memory::valid(addr))
        return;
    if (!(memory::read<uint8_t>(addr + memory::stringFlag) & (arch::isX86() ? 1 : 0x80)))
        return;

    if (std::find(strings.begin(), strings.end(), addr) == strings.end())
        strings.push_back(addr);
}

static void findStringLength() {
    std::vector<uptr> strings;
    std::vector<uptr> pending = {dump::game};
    std::unordered_set<uptr> seen;

    while (!pending.empty() && seen.size() < 4096) {
        auto inst = pending.back();
        pending.pop_back();

        if (!memory::valid(inst) || !seen.insert(inst).second)
            continue;

        addString(strings, nameString(inst));
        addString(strings, classString(inst));
        auto next = children(inst);
        pending.insert(pending.end(), next.begin(), next.end());
    }

    if (arch::isX86()) {
        std::vector<std::pair<uptr, uptr>> found;
        for (uptr data = 0; data < 0x40; data += sizeof(uptr)) {
            std::vector<std::pair<uptr, size_t>> samples;
            for (auto addr : strings) {
                auto ptr = memory::read<uptr>(addr + data);
                if (!memory::valid(ptr))
                    continue;
                auto value = memory::rawString(ptr);
                if (!value.empty())
                    samples.emplace_back(addr, value.size());
            }
            if (samples.size() < 2)
                continue;
            for (uptr size = 0; size < 0x40; size += sizeof(uptr)) {
                bool match = true;
                for (const auto& [addr, length] : samples)
                    match &= memory::read<size_t>(addr + size) == length;
                if (match)
                    found.emplace_back(data, size);
            }
        }
        if (found.size() != 1)
            dump::couldntFind();
        memory::stringData = found.front().first;
        memory::stringLength = found.front().second;
        return;
    }

    std::vector<uptr> found;
    for (uptr off = 0; off < memory::stringFlag; off += sizeof(uptr)) {
        bool used = false;
        bool match = true;
        for (auto addr : strings) {
            auto ptr = memory::read<uptr>(addr + memory::stringData);
            auto value = memory::rawString(ptr);

            if (value.size() < memory::stringFlag)
                continue;

            used = true;
            match &= memory::read<size_t>(addr + off) == value.size();
        }
        if (used && match)
            found.push_back(off);
    }

    memory::stringLength = dump::one(found);
}

void scan() {
    findStringFlag();

    std::vector<uptr> found;

    for (uptr off = 0x20; off < 0x200; off += 8) {
        layout.children = off;
        bool workspace = false;
        bool players = false;
        for (auto ptr : children(dump::game)) {
            workspace |= name(ptr) == "Workspace" && className(ptr) == "Workspace";
            players |= name(ptr) == "Players" && className(ptr) == "Players";
        }
        if (workspace && players)
            found.push_back(off);
    }

    layout.children = dump::one(found);

    auto workspace = findFirstChild(dump::game, "Workspace");
    auto players = findFirstChild(dump::game, "Players");
    std::vector<uptr> parents;
    for (auto off : dump::matches(workspace, &dump::game, sizeof(uptr), 0x200, sizeof(uptr))) {
        if (memory::read<uptr>(players + off) == dump::game)
            parents.push_back(off);
    }
    auto parent = dump::one(parents);

    std::vector<uptr> self;
    for (uptr off = 0; off < 0x40; off += 8) {
        if (memory::read<uptr>(dump::game + off) == dump::game)
            self.push_back(off);
    }
    auto thisOffset = dump::one(self);

    findStringLength();

    dump::add("Instance::NameContainer", layout.nameBase);
    dump::add("Instance::Name", layout.name);
    dump::add("Instance::ClassDescriptor", layout.descriptor);
    dump::add("Instance::ClassName", layout.className);
    dump::add("Instance::ChildrenStart", layout.children);
    dump::add("Instance::ChildrenEnd", layout.children + sizeof(uptr));
    dump::add("Instance::Parent", parent);
    dump::add("Instance::This", thisOffset);
    dump::add("Misc::StringFlag", memory::stringFlag);
    dump::add("Misc::StringLength", memory::stringLength);
}

}
