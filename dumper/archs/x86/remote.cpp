#include "dm.hpp"
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <set>
#include <vector>

namespace x86 {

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
    if (i == hits.end() || i->second.size() != 1) {
        dump::couldntFind();
    }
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
    if (hdr.magic != MH_MAGIC_64 || hdr.cputype != CPU_TYPE_X86_64 || !hdr.sizeofcmds || hdr.sizeofcmds > 0x100000)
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

    if (!text || !link || !sym.nsyms || !sym.strsize || !dysym.nindirectsyms || stubs.empty())
        dump::couldntFind();

    auto readLink = [&](uint64_t off, void* out, size_t size) {
        if (off < linkFile || off - linkFile > linkSize || size > linkSize - (off - linkFile))
            return false;
        return memory::read(base + link - text + (off - linkFile), out, size);
    };

    std::vector<nlist_64> symbols(sym.nsyms);
    std::vector<char> strings(sym.strsize);
    std::vector<uint32_t> indirect(dysym.nindirectsyms);
    if (!readLink(sym.symoff, symbols.data(), symbols.size() * sizeof(nlist_64)) ||
        !readLink(sym.stroff, strings.data(), strings.size()) ||
        !readLink(dysym.indirectsymoff, indirect.data(), indirect.size() * sizeof(uint32_t)))
        dump::couldntFind();

    std::set<uptr> found;
    for (const auto& sec : stubs) {
        if (!sec.reserved2 || sec.size % sec.reserved2)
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

static bool callsTarget(uptr fn, uptr target, size_t window = 0x120) {
    std::vector<uint8_t> bytes(window);
    if (!inText(fn) || !memory::read(fn, bytes.data(), bytes.size()))
        return false;

    for (size_t i = 0; i + 5 <= bytes.size();) {
        Insn in;
        if (!decode(bytes.data() + i, bytes.size() - i, in) || !in.length)
            break;
        if ((in.isCall || in.isJmp) && static_cast<uptr>(fn + i + in.relTarget) == target)
            return true;
        if (in.isRet || in.isTrap)
            break;
        i += in.length;
    }
    return false;
}

static uptr dealloc(uptr base, const MachO& img) {
    const auto free = stub(base, "_mi_free");
    const auto prep = stub(base, "_mi_free_prepare");
    const auto done = stub(base, "_mi_free_prepared");
    std::set<uptr> found;

    for (const auto& chunk : textChunks()) {
        for (size_t off = 0; off + 0x60 < chunk.owned && off + 4 <= chunk.bytes.size(); ++off) {
            if (chunk.bytes[off] != 0x55 || chunk.bytes[off + 1] != 0x48 || chunk.bytes[off + 2] != 0x89 || chunk.bytes[off + 3] != 0xe5)
                continue;

            const auto fn = chunk.start + off;
            if (fn < base + img.textStart || fn >= base + img.textEnd)
                continue;
            if (!callsTarget(fn, free, 0xc0) || !callsTarget(fn, prep, 0xc0) || !callsTarget(fn, done, 0xc0))
                continue;

            bool hasStats = false;
            for (size_t i = off; i + 2 < chunk.bytes.size() && i < off + 0xc0; ++i) {
                if (chunk.bytes[i] == 0x31 && chunk.bytes[i + 1] == 0xf6 &&
                    i + 4 < chunk.bytes.size() && chunk.bytes[i + 2] == 0x31 && chunk.bytes[i + 3] == 0xd2 &&
                    i + 6 < chunk.bytes.size() && chunk.bytes[i + 4] == 0x31 && chunk.bytes[i + 5] == 0xc9)
                    hasStats = true;
            }
            if (hasStats)
                found.insert(fn);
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

    for (auto pc : textReferences(target))
        found.insert(pc);

    data([&](uptr at, const uptr* words) {
        for (size_t i = 0; i < 5; ++i) {
            if (words[i] == target)
                cells.insert(at + i * 8);
        }
    });

    for (auto cell : cells) {
        for (auto pc : textReferences(cell))
            found.insert(pc);
    }

    return found;
}

static uptr tail(uptr fn) {
    std::vector<uint8_t> bytes(0x80);
    if (!memory::read(fn, bytes.data(), bytes.size()))
        return 0;

    for (size_t i = 0; i + 5 <= bytes.size();) {
        Insn in;
        if (!decode(bytes.data() + i, bytes.size() - i, in) || !in.length)
            break;
        if (in.isJmp && !in.isConditional && in.relTarget) {
            auto target = fn + i + in.length + in.relTarget;
            if (target >= fn && target - fn < 0x80) {
                i += in.length;
                continue;
            }
            if (inText(target))
                return target;
        }
        if (in.isRet || in.isTrap)
            break;
        i += in.length;
    }
    return 0;
}

static std::map<uptr, uptr> dispatches(uptr vt, const std::vector<uptr>& descs) {
    std::vector<std::set<uptr>> refSets;
    for (auto desc : descs) {
        refSets.push_back(refs(desc));
        if (refSets.back().empty())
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
        for (const auto& set : refSets) {
            bool hit = false;
            for (auto pc : set)
                if (pc >= fn && pc - fn < 0x80) {
                    hit = true;
                    break;
                }
            match &= hit;
        }

        const auto target = match ? (tail(fn) ? tail(fn) : fn) : 0;
        if (target && !found.emplace(target, vt + off).second)
            dump::couldntFind();
    }

    if (found.empty())
        dump::couldntFind();
    return found;
}

static bool valueString(uptr fn, bool byte) {
    if (!inText(fn))
        return false;
    uint8_t bytes[32]{};
    if (!memory::read(fn, bytes, sizeof(bytes)))
        return false;
    for (size_t i = 0; i + 3 < sizeof(bytes); ++i) {
        if (byte) {
            if (bytes[i] == 0x0f && bytes[i + 1] == 0xb6)
                return true;
            if (bytes[i] == 0x40 && bytes[i + 1] == 0x0f && bytes[i + 2] == 0xb6)
                return true;
        } else {
            if (bytes[i] == 0x8b && ((bytes[i + 1] & 0xc0) != 0xc0))
                return true;
        }
    }
    return false;
}

static bool stringString(uptr fn) {
    if (!inText(fn))
        return false;
    uint8_t bytes[32]{};
    if (!memory::read(fn, bytes, sizeof(bytes)))
        return false;
    for (size_t i = 0; i + 3 < sizeof(bytes); ++i) {
        if (bytes[i] == 0x48 && bytes[i + 1] == 0x8b && ((bytes[i + 2] & 0xc0) != 0xc0))
            return true;
        if (bytes[i] == 0x8b && ((bytes[i + 1] & 0xc0) != 0xc0))
            return true;
    }
    return inText(fn);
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

static std::array<unsigned char, 16> sig(uptr fn) {
    std::array<unsigned char, 16> bytes{};
    if (!inText(fn) || !memory::read(fn, bytes.data(), bytes.size()))
        dump::couldntFind();
    return bytes;
}

dump::Remote remote() {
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

    std::set<uptr> fireRefs;
    for (auto str : text::strings("fire"))
        for (auto pc : textReferences(str))
            fireRefs.insert(pc);
    if (fireRefs.empty())
        dump::couldntFind();

    auto fires = [&](uptr vt) {
        std::set<uptr> offs;
        unsigned empty = 0;
        for (size_t off = 0; off < 0x1000; off += 8) {
            const auto fn = memory::read<uptr>(vt + off);
            if (!inText(fn)) {
                if (++empty == 4)
                    break;
                continue;
            }
            empty = 0;
            for (auto pc : fireRefs) {
                if (pc >= fn && pc - fn < 0x40) {
                    offs.insert(off);
                    break;
                }
            }
        }
        return offs;
    };

    std::set<uptr> found;
    const auto eventFires = fires(eventVt);
    const auto unrelFires = fires(unrelVt);
    for (auto off : eventFires) {
        if (!unrelFires.count(off))
            continue;
        if (eventVt + off == eventDispatch || unrelVt + off == unrelDispatch)
            continue;
        if ((eventVt + off) - eventDispatch != (unrelVt + off) - unrelDispatch)
            continue;
        found.insert(off);
    }
    if (found.empty())
        dump::couldntFind();

    const auto eventOff = *found.begin();
    const auto unrelOff = eventOff;
    auto invokeDesc = unique(hits, "desc::InvokeServer");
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
        for (const auto& chunk : textChunks()) {
            for (size_t i = 0; i + 8 <= chunk.bytes.size() && i < chunk.owned; ++i) {
                const auto* p = chunk.bytes.data() + i;
                if (p[0] != 0x48 || p[1] != 0x8b || p[2] != 0x05 || p[7] != 0x5d || i + 9 > chunk.bytes.size() || p[8] != 0xc3)
                    continue;
                int32_t disp = 0;
                std::memcpy(&disp, p + 3, sizeof(disp));
                auto at = chunk.start + i + 7 + disp;
                if (hits["types::EnumRegistry"].count(at))
                    found.insert(at);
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
