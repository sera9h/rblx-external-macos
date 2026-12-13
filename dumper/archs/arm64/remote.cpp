#include "dm.hpp"
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <set>
#include <vector>

namespace arm64 {

using Hits = std::map<std::string, std::set<uptr>>;

static const std::map<std::string, std::string> types = {
    {"null", "Null"},
    {"Instance", "Instance"},
    {"Object", "Object"},
    {"bool", "Bool"},
    {"float", "Float"},
    {"int", "Int32"},
    {"int64", "Int64"},
    {"double", "Double"},
    {"string", "String"},
    {"ContentId", "ContentId"},
    {"Array", "Array"},
    {"Dictionary", "Dictionary"},
    {"BinaryString", "BinaryString"},
    {"buffer", "Buffer"}
};

static const std::map<std::string, std::string> events = {
    {"RemoteOnInvokeClient", "OnInvokeClient"},
    {"RemoteOnInvokeError", "OnInvokeError"},
    {"RemoteOnInvokeSuccess", "OnInvokeSuccess"}
};

static const std::array<std::pair<const char*, const char*>, 3> classes = {{
    {"RemoteEvent", "N3RBX11RemoteEventE"},
    {"UnreliableRemoteEvent", "N3RBX21UnreliableRemoteEventE"},
    {"RemoteFunction", "N3RBX14RemoteFunctionE"}
}};

static uptr unique(const Hits& hits, const std::string& field) {
    auto i = hits.find(field);
    if (i == hits.end() || i->second.size() != 1)
        dump::couldntFind();

    return *i->second.begin();
}

static bool starts(const std::string& str, const char* start) {
    return str.rfind(start, 0) == 0;
}

static bool inText(uptr p) {
    for (const auto& s : memory::segments)
        if (s.name == "__TEXT" && p >= s.start && p - s.start < s.size)
            return true;

    return false;
}

static bool inData(uptr p) {
    for (const auto& s : memory::segments)
        if (s.name.rfind("__DATA", 0) == 0 && p >= s.start && p - s.start < s.size)
            return true;

    return false;
}

static uptr address(uptr pc, unsigned reg) {
    uint32_t adrp = memory::read<uint32_t>(pc), add = memory::read<uint32_t>(pc + 4);
    if ((adrp & 0x9f00001f) != (0x90000000 | reg) || (add & 0xffc003ff) != (0x91000000 | (reg << 5) | reg))
        return 0;
    int64_t pages = ((adrp >> 29) & 3) | (((adrp >> 5) & 0x7ffff) << 2);
    if (pages & (1 << 20))
        pages -= 1 << 21;
    return static_cast<uptr>(static_cast<intptr_t>(pc & ~uptr(0xfff)) + pages * 0x1000) + ((add >> 10) & 0xfff);
}

static uptr branch(uint32_t op, uptr pc) {
    if ((op & 0xfc000000) != 0x94000000)
        return 0;
    int64_t off = op & 0x03ffffff;
    if (off & (1 << 25))
        off -= 1 << 26;
    return static_cast<uptr>(static_cast<intptr_t>(pc) + off * 4);
}

static uptr jump(uint32_t op, uptr pc) {
    if ((op & 0xfc000000) != 0x14000000)
        return 0;
    int64_t off = op & 0x03ffffff;
    if (off & (1 << 25))
        off -= 1 << 26;
    return static_cast<uptr>(static_cast<intptr_t>(pc) + off * 4);
}

static bool valueString(uptr fn, bool byte) {
    const auto load = memory::read<uint32_t>(fn);
    const auto call = jump(memory::read<uint32_t>(fn + 4), fn + 4);
    const auto wanted = byte ? 0x39402020 : 0xb9400820;
    return inText(fn) && load == wanted && inText(call);
}

static bool stringString(uptr fn) {
    return inText(fn) && memory::read<uint32_t>(fn) == 0xf8408429 &&
        memory::read<uint32_t>(fn + 4) == 0xf100013f &&
        memory::read<uint32_t>(fn + 8) == 0x9a8103e0 &&
        inText(jump(memory::read<uint32_t>(fn + 12), fn + 12));
}

static uptr toString(const Hits& hits) {
    const auto boolVt = memory::read<uptr>(unique(hits, "types::Bool"));
    const auto intVt = memory::read<uptr>(unique(hits, "types::Int32"));
    const auto strVt = memory::read<uptr>(unique(hits, "types::String"));
    if (!inData(boolVt) || !inData(intVt) || !inData(strVt))
        dump::couldntFind();

    std::set<uptr> found;
    for (size_t off = 0; off < 0x100; off += 8) {
        if (valueString(memory::read<uptr>(boolVt + off), true) &&
            valueString(memory::read<uptr>(intVt + off), false) &&
            stringString(memory::read<uptr>(strVt + off)))
            found.insert(off);
    }

    if (found.size() != 1)
        dump::couldntFind();
    return *found.begin();
}

static std::vector<std::pair<uptr, uptr>> inits(const std::string& str) {
    std::set<std::pair<uptr, uptr>> found;
    for (auto s : text::strings(str)) {
        for (auto ref : textReferences(s, 1, 1, true)) {
            if (ref < 8 || !inText(ref - 8) || memory::read<uint32_t>(ref + 12) != 0xaa1303e0)
                continue;
            const auto desc = address(ref - 8, 19);
            if (!inData(desc) || desc % 8)
                continue;
            for (uptr pc = ref + 16; pc <= ref + 0x40 && inText(pc); pc += 4) {
                const auto ctor = branch(memory::read<uint32_t>(pc), pc);
                if (!ctor)
                    continue;
                if (inText(ctor))
                    found.emplace(desc, ctor);
                break;
            }
        }
    }
    return {found.begin(), found.end()};
}

template <class F>
static void data(F&& visit) {
    for (const auto& seg : memory::segments) {
        if (seg.name.rfind("__DATA", 0) != 0)
            continue;
        for (size_t at = 0; at < seg.size; at += 0x10000) {
            std::vector<unsigned char> bytes(std::min<size_t>(0x10000 + 40, seg.size - at));
            if (!memory::read(seg.start + at, bytes.data(), bytes.size()))
                continue;
            for (size_t i = 0; i < 0x10000 && i + 40 <= bytes.size(); i += 8) {
                uptr word[5];
                std::memcpy(word, bytes.data() + i, sizeof(word));
                visit(seg.start + at + i, word);
            }
        }
    }
}

static uptr stub(uptr base, const std::string& name) {
    auto hdr = memory::read<mach_header_64>(base);
    if (hdr.magic != MH_MAGIC_64 || hdr.cputype != CPU_TYPE_ARM64 || !hdr.sizeofcmds || hdr.sizeofcmds > 0x100000)
        dump::couldntFind();

    std::vector<uint8_t> cmds(hdr.sizeofcmds);
    if (!memory::read(base + sizeof(hdr), cmds.data(), cmds.size()))
        dump::couldntFind();

    uptr text = 0, link = 0;
    uint64_t linkFile = 0, linkSize = 0;
    symtab_command sym{};
    dysymtab_command dysym{};
    std::vector<section_64> stubs;

    for (size_t at = 0, n = 0; n < hdr.ncmds; ++n) {
        if (at + sizeof(load_command) > cmds.size())
            dump::couldntFind();

        load_command cmd;
        std::memcpy(&cmd, cmds.data() + at, sizeof(cmd));
        if (cmd.cmdsize < sizeof(cmd) || cmd.cmdsize > cmds.size() - at)
            dump::couldntFind();

        if (cmd.cmd == LC_SEGMENT_64 && cmd.cmdsize >= sizeof(segment_command_64)) {
            segment_command_64 seg;
            std::memcpy(&seg, cmds.data() + at, sizeof(seg));
            if (seg.nsects > (cmd.cmdsize - sizeof(seg)) / sizeof(section_64))
                dump::couldntFind();

            std::string segName(seg.segname, strnlen(seg.segname, 16));

            if (segName == "__TEXT")
                text = seg.vmaddr;
            if (segName == "__LINKEDIT") {
                link = seg.vmaddr;
                linkFile = seg.fileoff;
                linkSize = seg.filesize;
            }

            for (uint32_t i = 0; i < seg.nsects; ++i) {
                section_64 sec;
                std::memcpy(&sec, cmds.data() + at + sizeof(seg) + i * sizeof(sec), sizeof(sec));
                if ((sec.flags & SECTION_TYPE) == S_SYMBOL_STUBS && sec.reserved2)
                    stubs.push_back(sec);
            }
        } else if (cmd.cmd == LC_SYMTAB && cmd.cmdsize >= sizeof(sym))
            std::memcpy(&sym, cmds.data() + at, sizeof(sym));
        else if (cmd.cmd == LC_DYSYMTAB && cmd.cmdsize >= sizeof(dysym))
            std::memcpy(&dysym, cmds.data() + at, sizeof(dysym));

        at += cmd.cmdsize;
    }

    if (!text || !link || !sym.nsyms || !sym.strsize || !dysym.nindirectsyms || stubs.empty() || sym.nsyms > 4000000 || sym.strsize > 0x8000000 || dysym.nindirectsyms > 4000000)
        dump::couldntFind();

    auto readLink = [&](uint64_t off, void* out, size_t size) {
        if (off < linkFile || off - linkFile > linkSize || size > linkSize - (off - linkFile))
            return false;
        return memory::read(base + link - text + (off - linkFile), out, size);
    };

    std::vector<nlist_64> symbols(sym.nsyms);
    std::vector<char> strings(sym.strsize);
    std::vector<uint32_t> indirect(dysym.nindirectsyms);
    if (!readLink(sym.symoff, symbols.data(), symbols.size() * sizeof(nlist_64)) || !readLink(sym.stroff, strings.data(), strings.size()) || !readLink(dysym.indirectsymoff, indirect.data(), indirect.size() * sizeof(uint32_t)))
        dump::couldntFind();

    std::set<uptr> found;

    for (const auto& sec : stubs) {
        if (sec.size % sec.reserved2)
            continue;
        const size_t count = sec.size / sec.reserved2;
        if (sec.reserved1 > indirect.size() || count > indirect.size() - sec.reserved1)
            continue;

        for (size_t i = 0; i < count; ++i) {
            const auto index = indirect[sec.reserved1 + i];
            if (index & (INDIRECT_SYMBOL_LOCAL | INDIRECT_SYMBOL_ABS) || index >= symbols.size())
                continue;
            const auto str = symbols[index].n_un.n_strx;
            if (str >= strings.size() || !std::memchr(strings.data() + str, 0, strings.size() - str) || name != strings.data() + str)
                continue;
            auto addr = base + sec.addr - text + i * sec.reserved2;
            if (inText(addr))
                found.insert(addr);
        }
    }

    if (found.size() != 1)
        dump::couldntFind();

    return *found.begin();
}

static bool mov0(uint32_t op, unsigned reg) {
    return (op & 0x7f80001f) == (0x52800000 | reg) && ((op >> 5) & 0xffff) == 0;
}

static uptr dealloc(uptr base, const MachO& img) {
    const auto free = stub(base, "_mi_free");
    const auto prep = stub(base, "_mi_free_prepare");
    const auto done = stub(base, "_mi_free_prepared");
    std::set<uptr> found;

    for (uptr at = img.textStart; at < img.textEnd; at += 0x10000) {
        const auto size = std::min<uptr>(0x10000 + 0x200, img.textEnd - at);
        std::vector<uint8_t> bytes(size);
        if (!memory::read(base + at, bytes.data(), bytes.size()))
            continue;

        for (size_t off = 0; off + 0x200 <= bytes.size() && off < 0x10000; off += 4) {
            uint32_t op;
            std::memcpy(&op, bytes.data() + off, 4);
            if ((op & 0xffc003ff) != 0xd10003ff)
                continue;

            bool hasFree = false, hasPrep = false, hasDone = false, hasStats = false;
            for (size_t i = 0; i + 4 <= 0x200; i += 4) {
                uint32_t insn;
                std::memcpy(&insn, bytes.data() + off + i, 4);
                const auto pc = base + at + off + i;
                const auto call = branch(insn, pc);
                const auto jumpTo = jump(insn, pc);

                hasFree |= call == free || jumpTo == free;
                hasPrep |= call == prep;
                hasDone |= call == done;

                if (call && call != free && call != prep && call != done && i >= 12) {
                    uint32_t a, b, c;
                    std::memcpy(&a, bytes.data() + off + i - 12, 4);
                    std::memcpy(&b, bytes.data() + off + i - 8, 4);
                    std::memcpy(&c, bytes.data() + off + i - 4, 4);
                    hasStats |= mov0(a, 0) && mov0(b, 1) && mov0(c, 2);
                }

                if ((insn & 0xfffffc1f) == 0xd65f0000)
                    break;
            }

            if (hasFree && hasPrep && hasDone && hasStats)
                found.insert(base + at + off);
        }
    }

    if (found.size() != 1)
        dump::couldntFind();
    return *found.begin();
}

template <class F>
static uptr field(uptr desc, F&& match, size_t size = 0x200) {
    std::set<uptr> found;
    for (size_t off = 0; off + 8 <= size; off += 8) {
        const auto value = memory::read<uptr>(desc + off);
        if (match(value))
            found.insert(desc + off);
    }
    if (found.size() != 1)
        dump::couldntFind();
    return *found.begin();
}

static std::set<uptr> refs(uptr target) {
    std::set<uptr> found;
    std::set<uptr> cells;
    auto code = textReferences(target, 32, 4, false);
    found.insert(code.begin(), code.end());

    data([&](uptr at, const uptr* words) {
        for (size_t i = 0; i < 5; ++i) {
            if (words[i] == target)
                cells.insert(at + i * 8);
        }
    });

    for (auto cell : cells) {
        auto refs = textReferences(cell, 32, 4, false);
        found.insert(refs.begin(), refs.end());
    }

    return found;
}

static uptr tail(uptr fn) {
    for (size_t off = 0; off < 0x80; off += 4) {
        const auto op = memory::read<uint32_t>(fn + off);
        const auto target = jump(op, fn + off);
        if (target) {
            if (target >= fn && target - fn < 0x80)
                continue;
            for (size_t back = 4; back <= 24 && back <= off; back += 4) {
                const auto arg = memory::read<uint32_t>(fn + off - back);
                if ((arg & 0x7fe00c1f) == 0x1a800404)
                    return target;
            }
            return 0;
        }
        if ((op & 0xfffffc1f) == 0xd65f0000)
            return 0;
    }
    return 0;
}

static std::map<uptr, uptr> dispatches(uptr vt, const std::vector<uptr>& descs) {
    std::vector<std::set<uptr>> refs;
    for (auto desc : descs) {
        refs.push_back(arm64::refs(desc));
        if (refs.back().empty())
            dump::couldntFind();
    }

    std::map<uptr, uptr> found;
    unsigned empty = 0;
    for (size_t off = 0; off < 0x1000; off += 8) {
        const auto fn = memory::read<uptr>(vt + off);
        if (!inText(fn)) {
            if (++empty == 4)
                break;
            continue;
        }
        empty = 0;

        bool match = true;
        for (const auto& set : refs) {
            bool ref = false;
            for (auto pc : set)
                if (pc >= fn && pc - fn < 0x40) {
                    ref = true;
                    break;
                }
            match &= ref;
        }
        const auto target = match ? tail(fn) : 0;
        if (target && !found.emplace(target, vt + off).second)
            dump::couldntFind();
    }

    if (found.empty())
        dump::couldntFind();
    return found;
}

static std::array<unsigned char, 16> sig(uptr fn) {
    std::array<unsigned char, 16> bytes{};
    if (!inText(fn) || !memory::read(fn, bytes.data(), bytes.size()))
        dump::couldntFind();

    return bytes;
}

dump::Remote remote() {
    if (arch::isX86())
        dump::x86Unsupported();

    const auto base = memory::base();
    const auto& img = macho;
    if (!img.valid)
        dump::couldntFind();

    Hits hits;

    memory::cache(true);

    data([&](uptr at, const uptr* w) {
        if (!memory::inImage(w[0]) || !memory::valid(w[1]))
            return;
        auto name = memory::readString(w[1]);
        if (!types.count(name) && !events.count(name) && name != "FireServer" && name != "InvokeServer" && name != "OnClientEvent" && name != "OnServerEvent" && name != "OnRemoteServerEvent")
            return;
        if (w[4] != 1 && name != "OnServerEvent" && name != "OnRemoteServerEvent")
            return;
        auto type = rtti::name(at);
        if (auto i = types.find(name); i != types.end() && starts(type, "RBX::Reflection::TType<"))
            hits["types::" + i->second].insert(at);
        if (auto i = events.find(name); i != events.end() && starts(type, "RBX::Reflection::RemoteEventDesc<RBX::RemoteFunction,"))
            hits["events::" + i->second].insert(at);
        if (name == "OnServerEvent" && starts(type, "RBX::Reflection::RemoteEventDesc<RBX::RemoteEvent,"))
            hits["events::RemoteServer"].insert(at);
        if (name == "OnRemoteServerEvent" && starts(type, "RBX::Reflection::RemoteEventDesc<RBX::RemoteEvent,"))
            hits["events::RemoteRemoteServer"].insert(at);
        if (name == "OnServerEvent" && starts(type, "RBX::Reflection::RemoteEventDesc<RBX::UnreliableRemoteEvent,"))
            hits["events::UnreliableServer"].insert(at);
        if (name == "OnRemoteServerEvent" && starts(type, "RBX::Reflection::RemoteEventDesc<RBX::UnreliableRemoteEvent,"))
            hits["events::UnreliableRemoteServer"].insert(at);
        if (name == "FireServer" && starts(type, "RBX::Reflection::BoundFuncDesc<RBX::RemoteEvent,"))
            hits["desc::EventFire"].insert(at);
        if (name == "FireServer" && starts(type, "RBX::Reflection::BoundFuncDesc<RBX::UnreliableRemoteEvent,"))
            hits["desc::UnreliableFire"].insert(at);
        if (name == "OnClientEvent" && starts(type, "RBX::Reflection::RemoteEventDesc<RBX::RemoteEvent,"))
            hits["events::OnClientEvent"].insert(at);
        if (name == "OnClientEvent" && starts(type, "RBX::Reflection::RemoteEventDesc<RBX::UnreliableRemoteEvent,"))
            hits["events::UnreliableOnClientEvent"].insert(at);
        if (name == "InvokeServer" && starts(type, "RBX::Reflection::BoundYieldFuncDesc<RBX::RemoteFunction,"))
            hits["desc::InvokeServer"].insert(at);
    });

    bool missing = false;

    for (const auto& [name, field] : types)
        missing |= hits["types::" + field].empty();
    if (missing) {
        const auto str = unique(hits, "types::String");
        std::set<uptr> ctors;
        for (auto [desc, ctor] : inits("string"))
            if (desc == str)
                ctors.insert(ctor);
        if (ctors.size() != 1)
            dump::couldntFind();
        const auto ctor = *ctors.begin();
        for (const auto& [name, field] : types) {
            if (!hits["types::" + field].empty())
                continue;
            for (auto [desc, target] : inits(name))
                if (target == ctor && memory::read<uptr>(desc) == 0)
                    hits["types::" + field].insert(desc);
        }
    }
    for (const auto& [name, field] : types)
        unique(hits, "types::" + field);
    for (const auto& [name, field] : events)
        unique(hits, "events::" + field);
    for (const auto* field : {"desc::EventFire", "desc::UnreliableFire", "desc::InvokeServer", "events::OnClientEvent", "events::UnreliableOnClientEvent"})
        unique(hits, field);

    std::array<std::set<uptr>, 3> names, infos;
    for (size_t i = 0; i < classes.size(); ++i) {
        auto strings = text::strings(classes[i].second);
        names[i].insert(strings.begin(), strings.end());
        if (names[i].empty())
            dump::couldntFind();
    }

    data([&](uptr at, const uptr* w) {
        for (size_t i = 0; i < classes.size(); ++i)
            if (memory::valid(w[0]) && names[i].count(w[1]))
                infos[i].insert(at);
    });
    data([&](uptr at, const uptr* w) {
        for (size_t i = 0; i < classes.size(); ++i)
            if (w[0] == 0 && infos[i].count(w[1]) && inText(w[2]) && inText(w[3]) && inText(w[4]))
                hits[std::string("vtable::") + classes[i].first].insert(at + 16);
    });

    auto eventVt = unique(hits, "vtable::RemoteEvent");
    auto unrelVt = unique(hits, "vtable::UnreliableRemoteEvent");
    auto funcVt = unique(hits, "vtable::RemoteFunction");

    auto eventDispatches = dispatches(eventVt, {unique(hits, "events::RemoteServer"), unique(hits, "events::RemoteRemoteServer")});
    auto unrelDispatches = dispatches(unrelVt, {unique(hits, "events::UnreliableServer"), unique(hits, "events::UnreliableRemoteServer")});
    uptr eventDispatch = 0, unrelDispatch = 0;
    size_t shared = 0;
    for (const auto& [target, slot] : eventDispatches) {
        auto i = unrelDispatches.find(target);
        if (i == unrelDispatches.end())
            continue;
        eventDispatch = slot;
        unrelDispatch = i->second;
        ++shared;
    }
    if (shared != 1 || eventDispatch - eventVt != unrelDispatch - unrelVt)
        dump::couldntFind();

    auto eventDesc = unique(hits, "desc::EventFire");
    auto unrelDesc = unique(hits, "desc::UnreliableFire");
    auto invokeDesc = unique(hits, "desc::InvokeServer");
    auto slotField = [&](uptr desc) {
        std::set<uptr> found;
        for (size_t off = 0; off + 16 <= 0x200; off += 8) {
            const auto index = memory::read<uptr>(desc + off);
            const auto flag = memory::read<uptr>(desc + off + 8);
            if (index && index <= 0x1000 && !(index % 8) && flag == 1)
                found.insert(desc + off);
        }
        if (found.size() != 1)
            dump::couldntFind();
        return *found.begin();
    };
    const auto eventField = slotField(eventDesc);
    const auto unrelField = slotField(unrelDesc);
    if (eventField - eventDesc != unrelField - unrelDesc)
        dump::couldntFind();
    const auto eventOff = memory::read<uptr>(eventField);
    const auto unrelOff = memory::read<uptr>(unrelField);
    const auto invokeSlot = field(invokeDesc, [](uptr p) { return inText(p); });
    const auto functionDispatch = funcVt + (eventDispatch - eventVt);
    const auto functionMethod = memory::read<uptr>(functionDispatch);
    const auto invokeRefs = refs(unique(hits, "events::OnInvokeClient"));
    bool functionRef = false;
    for (auto pc : invokeRefs)
        functionRef |= pc >= functionMethod && pc - functionMethod < 0x100;
    if (!functionRef)
        dump::couldntFind();

    std::map<std::string, uptr> slots = {
        {"EventFire", eventVt + eventOff},
        {"EventDispatch", eventDispatch},
        {"UnreliableFire", unrelVt + unrelOff},
        {"UnreliableDispatch", unrelDispatch},
        {"FunctionDispatch", functionDispatch},
        {"InvokeServerDesc", invokeSlot}
    };

    std::map<std::string, uptr> methods = {
        {"EventFireServer", memory::read<uptr>(slots.at("EventFire"))},
        {"EventDispatch", memory::read<uptr>(slots.at("EventDispatch"))},
        {"UnreliableFireServer", memory::read<uptr>(slots.at("UnreliableFire"))},
        {"UnreliableDispatch", memory::read<uptr>(slots.at("UnreliableDispatch"))},
        {"FunctionDispatch", memory::read<uptr>(slots.at("FunctionDispatch"))},
        {"InvokeServer", memory::read<uptr>(slots.at("InvokeServerDesc"))}
    };

    for (auto [name, fn] : methods)
        if (fn < base + img.textStart || fn >= base + img.textEnd || img.textEnd - (fn - base) < 16)
            dump::couldntFind();

    data([&](uptr at, const uptr* w) {
        if (!memory::valid(w[0]) || w[1] <= w[0] || w[2] < w[1] || (w[1] - w[0]) % 8 || w[1] - w[0] < 80 || w[1] - w[0] > 8192 * 8 || w[2] - w[0] > 8192 * 8)
            return;
        uptr first[2]{};
        if (!memory::read(w[0], first, sizeof(first)) || !memory::valid(first[0]) || !memory::valid(first[1]) || !starts(rtti::name(first[0]), "RBX::Reflection::EnumDesc<") || !starts(rtti::name(first[1]), "RBX::Reflection::EnumDesc<"))
            return;
        std::vector<uptr> list((w[1] - w[0]) / 8);
        if (!memory::read(w[0], list.data(), list.size() * 8))
            return;
        bool mat = false, code = false;
        for (auto e : list) {
            if (!memory::valid(e))
                continue;
            auto name = memory::readString(memory::read<uptr>(e + 8));
            if (name == "Material" && starts(rtti::name(e), "RBX::Reflection::EnumDesc<"))
                mat = true;
            if (name == "KeyCode" && starts(rtti::name(e), "RBX::Reflection::EnumDesc<"))
                code = true;
            if (mat && code) {
                hits["types::EnumRegistry"].insert(at);
                break;
            }
        }
    });

    if (hits["types::EnumRegistry"].size() > 1) {
        std::set<uptr> found;
        for (const auto& seg : memory::segments) {
            if (seg.name != "__TEXT")
                continue;
            for (size_t off = 0; off < seg.size; off += 0x10000) {
                std::vector<uint32_t> ops(std::min<size_t>(0x10000 + 16, seg.size - off) / 4);
                if (!memory::read(seg.start + off, ops.data(), ops.size() * 4))
                    continue;
                for (size_t i = 0; i + 3 < ops.size() && i < 0x4000; ++i) {
                    auto adrp = ops[i], ldr = ops[i + 1];
                    if ((adrp & 0x9f00001f) != 0x90000008 || (ldr & 0xffc003ff) != 0xf9400100 || ops[i + 2] != 0xa8c17bfd || ops[i + 3] != 0xd65f03c0)
                        continue;
                    int64_t pages = ((adrp >> 29) & 3) | (((adrp >> 5) & 0x7ffff) << 2);
                    if (pages & (1 << 20)) pages -= 1 << 21;
                    uptr at = ((seg.start + off + i * 4) & ~uptr(0xfff)) + pages * 0x1000 + ((ldr >> 10) & 0xfff) * 8;
                    if (hits["types::EnumRegistry"].count(at))
                        found.insert(at);
                }
            }
        }
        hits["types::EnumRegistry"] = std::move(found);
    }

    auto enums = unique(hits, "types::EnumRegistry");

    auto free = dealloc(base, img);

    std::map<std::string, std::array<unsigned char, 16>> sigs = {
        {"EventFire", sig(methods.at("EventFireServer"))},
        {"EventDispatch", sig(methods.at("EventDispatch"))},
        {"UnreliableFire", sig(methods.at("UnreliableFireServer"))},
        {"UnreliableDispatch", sig(methods.at("UnreliableDispatch"))},
        {"InvokeServer", sig(methods.at("InvokeServer"))},
        {"FunctionDispatch", sig(methods.at("FunctionDispatch"))}};
    memory::cache(false);

    dump::Remote out;
    out.sigs = sigs;

    for (const auto& [name, val] : methods)
        out.fields["RemoteMethods::" + name] = val - base;

    for (const auto& [name, val] : slots)
        out.fields["RemoteSlots::" + name] = val - base;

    for (const auto& [name, field] : events)
        out.fields["RemoteEvents::" + field] = unique(hits, "events::" + field) - base;

    out.fields["RemoteEvents::OnClientEvent"] = unique(hits, "events::OnClientEvent") - base;
    out.fields["RemoteEvents::UnreliableOnClientEvent"] = unique(hits, "events::UnreliableOnClientEvent") - base;
    for (const auto& [name, field] : types)
        out.fields["RemoteTypes::" + field] = unique(hits, "types::" + field) - base;
    out.fields["RemoteTypes::EnumRegistry"] = enums - base;
    out.fields["Alloc::Deallocate"] = free - base;
    out.fields["Reflection::TextStart"] = img.textStart;
    out.fields["Reflection::TextEnd"] = img.textEnd;
    out.fields["Reflection::ToStringMember"] = toString(hits);
    return out;
}

}
