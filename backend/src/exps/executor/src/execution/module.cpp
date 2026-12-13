#include "dm.hpp"
#include <iostream>

namespace script {

constexpr const char* plm = "CoreGui.RobloxGui.Modules.PlayerList.PlayerListManager";

bool findBridge(uptr game, Bridge& out) {
    auto root = instance::findFirstChild(game, "CoreGui.RobloxGui.Seraph");
    if (!memory::valid(root))
        return false;

    out.load = instance::findFirstChild(root, "Load.Id");
    out.http = instance::findFirstChild(root, "HTTP.Id");
    out.byte = instance::findFirstChild(root, "Bytecode.Id");
    out.scriptable = instance::findFirstChild(root, "Property.Id");

    return memory::valid(out.load) && memory::valid(out.http) && memory::valid(out.byte) &&
        memory::valid(out.scriptable);
}

bool attached() {
    if (memory::machTask() != MACH_PORT_NULL)
        return true;

    if (!memory::attach()) {
        std::cerr << "attach failed\n";
        return false;
    }

    return true;
}

bool open(Data& data) {
    if (!attached())
        return false;

    data.game = gov::game(memory::base());
    if (!memory::valid(data.game))
        return false;

    data.sc = instance::findFirstChildOfClass(data.game, "ScriptContext");
    data.plm = instance::findFirstChild(data.game, plm);

    if (!memory::valid(data.sc) || !memory::valid(data.plm))
        return false;

    return true;
}

uptr bytecode(uptr inst, uptr offset, uptr limit) {
    auto p = memory::read<uptr>(inst + offset);
    if (!memory::valid(p))
        return 0;

    const uint8_t flag = memory::isX86() ? 1 : 0x80;
    if (!(memory::read<uint8_t>(p + Offsets::SharedString::Flag) & flag))
        return 0;

    auto data = memory::read<uptr>(p + Offsets::SharedString::Data);
    auto size = memory::read<uptr>(p + Offsets::SharedString::Size);
    if (!memory::valid(data) || !size || size > limit)
        return 0;

    return p;
}

uptr bytecode(uptr inst) {
    return bytecode(inst, Offsets::ModuleScript::Bytecode, 0x10000000);
}

bool fresh(uptr inst) {
    auto state = memory::read<uptr>(inst + Offsets::ModuleScript::Context);
    return (state & ~uptr(7)) == 0;
}

uptr donor(const Data& data) {
    auto root = instance::findFirstChild(data.game, "CoreGui");
    if (!memory::valid(root))
        root = data.game;

    std::vector<uptr> out{root};

    for (size_t i = 0; i < out.size() && i < 40000; i++) {
        auto inst = out[i];
        if (instance::className(inst) == "ModuleScript" && fresh(inst) && bytecode(inst))
            return inst;

        for (auto child : instance::children(inst))
            out.push_back(child);
    }

    return 0;
}

bool swap(const Data& data, uptr inst, const std::vector<uint8_t>& buf, Saved& out) {
    out.bc = bytecode(inst);
    if (!out.bc)
        return false;

    out.sc = data.sc;
    out.plm = data.plm;
    out.inst = inst;
    out.data = memory::read<uptr>(out.bc + Offsets::SharedString::Data);
    out.size = memory::read<uptr>(out.bc + Offsets::SharedString::Size);
    out.self = memory::read<uptr>(out.plm + Offsets::Instance::This);
    out.bypass = memory::read<uint8_t>(out.sc + Offsets::ScriptContext::RequireBypass);
    out.len = buf.size();
    out.buf = memory::allocate(out.len);

    if (!out.buf || !memory::write(out.buf, buf.data(), out.len)) {
        if (out.buf)
            memory::deallocate(out.buf, out.len);

        return false;
    }

    memory::write<uint8_t>(out.sc + Offsets::ScriptContext::RequireBypass, 1);
    memory::write<uptr>(out.bc + Offsets::SharedString::Data, out.buf);
    memory::write<uptr>(out.bc + Offsets::SharedString::Size, out.len);
    memory::write<uptr>(out.plm + Offsets::Instance::This, out.inst);

    return true;
}

void rst(const Saved& saved) {
    memory::write<uptr>(saved.plm + Offsets::Instance::This, saved.self);
    memory::write<uptr>(saved.bc + Offsets::SharedString::Data, saved.data);
    memory::write<uptr>(saved.bc + Offsets::SharedString::Size, saved.size);
    memory::write<uint8_t>(saved.sc + Offsets::ScriptContext::RequireBypass, saved.bypass);
    memory::deallocate(saved.buf, saved.len);
}

}
