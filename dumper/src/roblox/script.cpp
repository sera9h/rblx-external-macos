#include "dm.hpp"
#include <map>
#include <unordered_set>

namespace script {

static std::vector<uptr> ofClass(uptr root, const std::string& type) {
    std::vector<uptr> out;
    std::vector<uptr> pending{root};
    std::unordered_set<uptr> seen;

    for (size_t i = 0; i < pending.size() && i < 40000; i++) {
        auto inst = pending[i];
        if (!memory::valid(inst) || !seen.insert(inst).second)
            continue;
        if (instance::className(inst) == type)
            out.push_back(inst);
        auto next = instance::children(inst);
        pending.insert(pending.end(), next.begin(), next.end());
    }
    return out;
}

static uptr child(uptr inst, const std::string& wanted) {
    std::vector<uptr> found;
    for (auto ptr : instance::children(inst)) {
        if (instance::name(ptr) == wanted)
            found.push_back(ptr);
    }
    return found.size() == 1 ? found.front() : 0;
}

static bool longString(uptr object, uptr str, uint8_t head[8]) {
    uptr data = 0;
    size_t size = 0;

    if (!(memory::read<uint8_t>(object + str + memory::stringFlag) & (arch::isX86() ? 1 : 0x80)))
        return false;
    data = memory::read<uptr>(object + str + memory::stringData);
    size = memory::read<size_t>(object + str + memory::stringLength);

    if (!memory::valid(data) || size < 16 || size > 0x1000000)
        return false;
    if (!memory::read(data, head, 8))
        return false;

    bool zeros = true;
    for (int i = 0; i < 8; i++)
        zeros &= head[i] == 0;
    return !zeros;
}

static bool bytecodeObject(uptr value, uptr& str) {
    if (!memory::valid(value))
        return false;

    std::vector<uptr> found;
    uint8_t head[8]{};
    for (uptr off = 0; off <= 0x20; off += 8) {
        if (longString(value, off, head))
            found.push_back(off);
    }
    if (found.size() != 1)
        return false;
    str = found.front();
    return true;
}

static uptr scriptContext() {
    std::vector<uptr> found;
    for (auto inst : instance::children(dump::game)) {
        if (instance::className(inst) == "ScriptContext")
            found.push_back(inst);
    }
    return dump::one(found);
}

static uptr bytecodeField(const std::vector<uptr>& scripts, uptr& str) {
    std::map<uptr, int> bytecodeHits;
    std::map<uptr, int> stringHits;
    int usable = 0;

    for (auto inst : scripts) {
        std::vector<uptr> hits;
        uptr inner = 0;
        for (uptr off = 0x80; off < 0x280; off += 8) {
            auto value = memory::read<uptr>(inst + off);
            uptr at = 0;
            if (!bytecodeObject(value, at))
                continue;
            hits.push_back(off);
            inner = at;
        }
        if (hits.size() != 1)
            continue;
        usable++;
        bytecodeHits[hits.front()]++;
        stringHits[inner]++;
    }

    if (!usable)
        dump::couldntFind();

    std::vector<uptr> bytecodeFound;
    for (auto [off, n] : bytecodeHits) {
        if (n == usable)
            bytecodeFound.push_back(off);
    }

    std::vector<uptr> stringFound;
    for (auto [off, n] : stringHits) {
        if (n == usable)
            stringFound.push_back(off);
    }

    str = dump::one(stringFound);
    return dump::one(bytecodeFound);
}

void scan() {
    auto workspace = services::WorkspaceService();
    auto module = child(workspace, "ModuleScript");
    auto local = child(workspace, "LocalScript");
    auto allModules = ofClass(dump::game, "ModuleScript");
    std::vector<uptr> modules;
    std::vector<uptr> locals;

    if (memory::valid(module) && instance::className(module) == "ModuleScript")
        modules.push_back(module);
    else
        modules = allModules;

    if (memory::valid(local) && instance::className(local) == "LocalScript")
        locals.push_back(local);
    else
        locals = ofClass(dump::game, "LocalScript");

    if (modules.empty() || locals.empty())
        dump::couldntFind();

    uptr moduleStr = 0;
    uptr localStr = 0;
    auto bytecode = bytecodeField(modules, moduleStr);
    auto localBytecode = bytecodeField(locals, localStr);
    if (moduleStr != localStr)
        dump::couldntFind();

    dump::add("LocalScript::Bytecode", localBytecode);
    dump::add("ModuleScript::Bytecode", bytecode);
    dump::add("SharedString::Data", moduleStr + memory::stringData);
    dump::add("SharedString::Size", moduleStr + memory::stringLength);
    dump::add("SharedString::Flag", moduleStr + memory::stringFlag);

    auto coregui = child(dump::game, "CoreGui");
    auto robloxgui = child(coregui, "RobloxGui");
    auto required = child(child(child(robloxgui, "Modules"), "PlayerList"), "PlayerListManager");

    std::vector<uptr> context;
    for (uptr off = 0x100; off < 0x1c0; off += 8) {
        if (off == bytecode)
            continue;

        int fresh = 0;
        int loaded = 0;
        int bad = 0;
        bool marked = true;
        for (auto module : allModules) {
            auto word = memory::read<uptr>(module + off);
            auto tagged = word & ~uptr(7);
            if (tagged == 0)
                fresh++;
            else if (memory::valid(tagged)) {
                loaded++;
                marked &= (word & 7) != 0;
            } else
                bad++;
        }

        if (bad || !fresh || !loaded || !marked)
            continue;
        if (memory::valid(required)) {
            auto word = memory::read<uptr>(required + off);
            if ((word & ~uptr(7)) == 0 || (word & 7) == 0)
                continue;
        }
        context.push_back(off);
    }

    dump::add("ModuleScript::Context", dump::one(context));

    auto bypass = arch::requireBypass();
    if (memory::read<uint8_t>(scriptContext() + bypass) != 0)
        dump::couldntFind();
    dump::add("ScriptContext::RequireBypass", bypass);
}

}
