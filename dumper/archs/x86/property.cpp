#include "dm.hpp"
#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <cstring>
#include <cstdlib>
#include <cxxabi.h>

namespace x86 {

static bool text(uptr addr) {
    for (const auto& seg : memory::segments) {
        if (seg.name != "__TEXT")
            continue;
        if (addr >= seg.start && addr - seg.start < seg.size)
            return true;
    }
    return false;
}

static bool lea(const uint8_t* buf, size_t size, size_t i, uptr address, uptr& target, uint8_t& reg) {
    x86::Insn in;
    if (!x86::decode(buf + i, size - i, in))
        return false;
    if (in.twoByte || in.opcode != 0x8d || !in.rip || !in.rexW)
        return false;

    target = address + in.length + in.disp;
    reg = in.reg;
    return true;
}

static bool jump(uptr fn, const uint8_t* buf, size_t size, uptr& target, int64_t& adj) {
    size_t at = 0;
    adj = 0;

    for (int step = 0; step < 32 && at < size; ++step) {
        x86::Insn in;
        if (!x86::decode(buf + at, size - at, in))
            return false;

        if (!in.twoByte && (in.opcode == 0x81 || in.opcode == 0x83) && in.rexW && in.mod == 3 && in.modrmRm == x86::REG_RDI) {
            int64_t imm = (in.opcode == 0x83)
                ? static_cast<int64_t>(static_cast<int8_t>(in.imm))
                : static_cast<int64_t>(static_cast<int32_t>(in.imm));
            uint8_t ext = in.reg & 7;
            if (ext == 0)
                adj += imm;
            else if (ext == 5)
                adj -= imm;
            else
                return false;
        } else if (in.isJmp) {
            if (in.twoByte || in.opcode != 0xe9)
                return false;
            target = fn + at + in.relTarget;
            return true;
        } else if (in.isRet || in.isCall || in.isConditional ||
                   x86::writes(in, x86::REG_RDI)) {
            return false;
        }

        at += in.length;
    }

    return false;
}

static bool resolve(uptr fn, int64_t& out, const x86::Context* context = nullptr, int depth = 0) {
    if (!text(fn))
        return false;

    uint8_t buf[0x80];
    size_t n = 0;
    for (const auto& seg : memory::segments) {
        if (fn >= seg.start && fn - seg.start < seg.size) {
            n = std::min<size_t>(sizeof(buf), seg.size - (fn - seg.start));
            break;
        }
    }
    if (!n || !memory::read(fn, buf, n))
        return false;
    if (n < 8)
        return false;

    auto a = x86::accessor(buf, n, context);
    if (a.step == x86::Step::Field && a.clean && a.thisReg == x86::REG_RDI) {
        out = a.disp + a.adjRdi;
        return true;
    }

    if (context && depth < 4 && n >= 26 && buf[0] == 0x55 && buf[1] == 0x48 && buf[2] == 0x89 && buf[3] == 0xe5 && buf[16] == 0x48 && buf[17] == 0x83 && buf[18] == 0xc7 && buf[20] == 0x5d && buf[21] == 0xe9) {
        if (buf[4] == 0x48 && buf[5] == 0x8d && buf[6] == 0x05 && buf[11] == 0x80 && buf[12] == 0x38 && buf[13] == 1 && buf[14] == 0x75 && buf[15] == 10 && n >= 39 && buf[26] == 0x48 && buf[27] == 0x81 && buf[28] == 0xc7 && buf[33] == 0x5d && buf[34] == 0xe9) {
            int32_t flagOff = 0, adjust = 0, branchOff = 0;
            std::memcpy(&flagOff, buf + 7, 4);
            std::memcpy(&adjust, buf + 29, 4);
            std::memcpy(&branchOff, buf + 35, 4);
            uint8_t flag = 0;
            if (!memory::read(fn + 11 + flagOff, &flag, 1))
                return false;
            if (flag == 1) {
                uint8_t target[27]{};
                int32_t disp = 0;
                std::memcpy(&disp, buf + 22, 4);
                if (memory::read(fn + 26 + disp, target, sizeof(target)) && target[0] == 0x55 && target[8] == 0x18 && target[9] == 0x48 && target[10] == 0x89 && target[11] == 0xfe && target[19] == 0xe8) {
                    out = static_cast<int8_t>(buf[19]);
                    return true;
                }
            } else {
                uint8_t target[16]{};
                if (memory::read(fn + 39 + branchOff, target, sizeof(target)) && target[0] == 0x55 && target[8] == 0x18 && target[9] == 0x48 && target[10] == 0x8d && target[11] == 0xb7) {
                    int32_t field = 0;
                    std::memcpy(&field, target + 12, 4);
                    out = adjust + field;
                    return true;
                }
            }
        }
        int32_t disp = 0;
        std::memcpy(&disp, buf + 22, sizeof(disp));
        auto adj = static_cast<int8_t>(buf[19]);
        auto nextCtx = *context;
        nextCtx.thisOffset += adj;
        int64_t sub = 0;
        if (resolve(fn + 26 + disp, sub, &nextCtx, depth + 1)) {
            out = adj + sub;
            return true;
        }
    }

    if (depth < 4) {
        uptr next = 0;
        int64_t adj = 0;
        if (jump(fn, buf, n, next, adj)) {
            int64_t sub = 0;
            x86::Context adjusted{};
            if (context) {
                adjusted = *context;
                adjusted.thisOffset += adj;
            }
            if (resolve(next, sub, context ? &adjusted : nullptr, depth + 1)) {
                out = adj + sub;
                return true;
            }
        }
    }

    return false;
}

static std::map<uptr, std::optional<int64_t>> offsets;

static bool cached(uptr fn, int64_t& out) {
    auto it = offsets.find(fn);
    if (it == offsets.end()) {
        int64_t value = 0;
        std::optional<int64_t> result;
        if (resolve(fn, value))
            result = value;
        it = offsets.emplace(fn, result).first;
    }
    if (!it->second)
        return false;
    out = *it->second;
    return true;
}

static bool descriptor(uptr addr, const std::string& name) {
    if (text(addr) || !memory::valid(addr))
        return false;

    auto text = memory::read<uptr>(addr + 0x8);
    if (!memory::valid(text) || memory::readString(text) != name)
        return false;

    return memory::inImage(memory::read<uptr>(addr + 0x30));
}

static std::string ownerOf(uptr desc) {
    auto owner = memory::read<uptr>(desc + 0x30);
    return memory::readString(memory::read<uptr>(owner + 0x8));
}

static bool demangle(uptr name, std::string& out) {
    if (!memory::inImage(name))
        return false;

    auto encoded = memory::rawString(name);
    if (encoded.empty() || encoded.front() != 'N')
        return false;

    int status = 0;
    char* decoded = abi::__cxa_demangle(encoded.c_str(), nullptr, nullptr, &status);
    if (status != 0 || !decoded) {
        std::free(decoded);
        return false;
    }

    out = decoded;
    std::free(decoded);
    return true;
}

static bool named(uptr info, std::string& out) {
    if (!memory::inImage(info))
        return false;
    return demangle(memory::read<uptr>(info + 8), out);
}

static bool offset(uptr info, const std::string& owner, int64_t& out, int depth) {
    if (depth > 8 || !memory::inImage(info))
        return false;

    auto single = memory::read<uptr>(info + 0x10);
    if (memory::inImage(single)) {
        int64_t sub = 0;
        if (offset(single, owner, sub, depth + 1)) {
            out = sub;
            return true;
        }
        return false;
    }

    auto count = memory::read<uint32_t>(info + 0x14);
    if (count > 64)
        return false;

    auto wanted = "RBX::" + owner + "Prop";
    for (uint32_t i = 0; i < count; ++i) {
        auto base = memory::read<uptr>(info + 0x18 + i * 0x10);
        auto flags = memory::read<int64_t>(info + 0x20 + i * 0x10);
        if (flags & 1)
            continue;

        std::string name;
        if (named(base, name) && name == wanted) {
            out = flags >> 8;
            return true;
        }
    }

    return false;
}

static bool rtti(const std::string& owner, uptr& out) {
    auto mangled = "N3RBX" + std::to_string(owner.size()) + owner + "E";
    auto names = x86::textStrings(mangled);
    if (names.empty())
        return false;

    for (const auto& seg : memory::segments) {
        if (seg.name == "__TEXT")
            continue;
        for (size_t at = 0; at < seg.size; at += 0x10000) {
            std::vector<uint8_t> bytes(std::min<size_t>(0x10000, seg.size - at));
            if (!memory::read(seg.start + at, bytes.data(), bytes.size()))
                continue;
            for (size_t i = 0; i + 8 <= bytes.size(); i += 8) {
                uptr word;
                std::memcpy(&word, bytes.data() + i, sizeof(word));
                if (std::find(names.begin(), names.end(), word) == names.end())
                    continue;
                auto info = seg.start + at + i - 8;
                if (memory::read<uptr>(info + 8) == word) {
                    out = info;
                    return true;
                }
            }
        }
    }
    return false;
}

static std::map<std::string, int64_t>& cache() {
    static std::map<std::string, int64_t> bases;
    return bases;
}

static bool base(const std::string& owner, int64_t& out) {
    if (owner.empty())
        return false;

    auto& bases = cache();
    auto it = bases.find(owner);
    if (it != bases.end()) {
        out = it->second;
        return true;
    }

    uptr info = 0;
    int64_t derived = 0;
    if (!rtti(owner, info) || !offset(info, owner, derived, 0) || derived < 0 || derived >= 0x8000)
        dump::couldntFind();

    out = derived;
    bases.emplace(owner, out);
    return true;
}

std::vector<uptr> fields(const std::string& name, const std::string& owner, uptr object) {
    auto names = x86::textStrings(name);
    if (names.empty())
        return {};

    int64_t adjust = 0;
    if (!owner.empty()) {
        if (object) {
            auto value = rtti::offset(object, owner + "Prop");
            if (!value || *value < 0 || *value >= 0x8000)
                return {};
            adjust = *value;
        } else if (!base(owner, adjust)) {
            return {};
        }
    }
    std::vector<uint8_t> sample;
    if (object) {
        sample.resize(0x1000);
        if (!memory::read(object, sample.data(), sample.size()))
            return {};
    }
    std::set<int64_t> found;

    for (const auto& ref : x86::ripLeas()) {
        if (std::find(names.begin(), names.end(), ref.target) == names.end())
            continue;
        const auto& chunk = x86::textChunks()[ref.chunk];
        const auto& bytes = chunk.bytes;
        size_t i = ref.offset;
        size_t lo = (i > 0x20) ? i - 0x20 : 0;
        size_t hi = std::min(bytes.size(), i + 0x60);
        std::set<int64_t> bases;
        std::set<int64_t> candidates;

        for (size_t j = lo; j + 7 <= hi; ++j) {
            uptr target;
            uint8_t reg;
            if (!lea(bytes.data(), bytes.size(), j, chunk.start + j, target, reg))
                continue;

            if (descriptor(target, name)) {
                auto actual = ownerOf(target);
                int64_t offset = adjust;
                if (owner.empty()) {
                    if (base(actual, offset))
                        bases.insert(offset);
                } else if (actual == owner) {
                    bases.insert(adjust);
                }
                continue;
            }

            if (reg != 1 || !text(target))
                continue;

            int64_t off = 0;
            if (cached(target, off) && off >= 0 && off < 0x8000) {
                candidates.insert(off);
            } else if (!sample.empty() && !owner.empty()) {
                x86::Context context{sample.data(), sample.size(), adjust};
                if (resolve(target, off, &context) && off >= 0 && off < 0x8000)
                    candidates.insert(off);
            }
        }

        for (auto offset : bases) {
            for (auto off : candidates)
                found.insert(off + offset);
        }
    }

    return {found.begin(), found.end()};
}

}

namespace x86 {

void resetProperties() {
    cache().clear();
    offsets.clear();
}

}
