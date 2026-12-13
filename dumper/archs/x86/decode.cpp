#include "dm.hpp"
#include <algorithm>
#include <optional>
#include <array>
#include <cstring>

namespace x86 {

static bool oneByteModrm(uint8_t op) {
    switch (op) {
        case 0x00: case 0x01: case 0x02: case 0x03:
        case 0x08: case 0x09: case 0x0a: case 0x0b:
        case 0x10: case 0x11: case 0x12: case 0x13:
        case 0x18: case 0x19: case 0x1a: case 0x1b:
        case 0x20: case 0x21: case 0x22: case 0x23:
        case 0x28: case 0x29: case 0x2a: case 0x2b:
        case 0x30: case 0x31: case 0x32: case 0x33:
        case 0x38: case 0x39: case 0x3a: case 0x3b:
        case 0x63:
        case 0x69: case 0x6b:
        case 0x80: case 0x81: case 0x83:
        case 0x84: case 0x85:
        case 0x86: case 0x87:
        case 0x88: case 0x89: case 0x8a: case 0x8b:
        case 0x8d:
        case 0x8f:
        case 0xc0: case 0xc1:
        case 0xc6: case 0xc7:
        case 0xd0: case 0xd1: case 0xd2: case 0xd3:
        case 0xf6: case 0xf7:
        case 0xfe: case 0xff:
            return true;
        default:
            return false;
    }
}

static bool twoByteModrm(uint8_t op) {
    if (op >= 0x10 && op <= 0x17)
        return true;
    if (op >= 0x28 && op <= 0x2f)
        return true;
    if (op >= 0x50 && op <= 0x6f)
        return true;
    if (op == 0x7e)
        return true;
    if (op >= 0x70 && op <= 0x76)
        return true;

    if (op >= 0x40 && op <= 0x4f)
        return true;

    if (op >= 0x90 && op <= 0x9f)
        return true;

    if (op == 0xa3 || op == 0xab || op == 0xb3 || op == 0xbb)
        return true;
    if (op == 0xa4 || op == 0xa5 || op == 0xac || op == 0xad)
        return true;
    if (op == 0xaf)
        return true;
    if (op == 0xb0 || op == 0xb1)
        return true;
    if (op == 0xb6 || op == 0xb7)
        return true;
    if (op == 0xbe || op == 0xbf)
        return true;

    if (op == 0x1e || op == 0x1f)
        return true;

    if (op >= 0xd0 && op <= 0xfe)
        return true;

    return false;
}

static void readDisp(const uint8_t* p, int size, int64_t& out) {
    if (size == 1) {
        out = static_cast<int8_t>(p[0]);
        return;
    }

    int32_t value;
    std::memcpy(&value, p, 4);
    out = value;
}

bool decode(const uint8_t* p, size_t max, Insn& out) {
    out = Insn{};
    if (!p)
        return false;
    max = std::min<size_t>(max, 15);
    size_t i = 0;

    bool pfx66 = false;

    while (i < max) {
        uint8_t b = p[i];
        if (b == 0x66) {
            pfx66 = true;
            ++i;
            continue;
        }
        if (b == 0x67)
            return false;
        if (b == 0xf0) {
            ++i;
            continue;
        }
        if (b == 0xf2) {
            ++i;
            continue;
        }
        if (b == 0xf3) {
            ++i;
            continue;
        }
        if (b == 0x2e || b == 0x36 || b == 0x3e || b == 0x26 || b == 0x64 || b == 0x65) {
            ++i;
            continue;
        }
        break;
    }

    bool rexR = false;
    bool rexB = false;
    if (i < max && (p[i] & 0xf0) == 0x40) {
        uint8_t rex = p[i++];
        out.rexW = (rex & 0x8) != 0;
        rexR = (rex & 0x4) != 0;
        rexB = (rex & 0x1) != 0;
        out.rexB = rexB;
    }

    out.operand16 = pfx66 && !out.rexW;
    if (i >= max)
        return false;

    uint8_t op = p[i++];
    bool hasModrm = false;
    int immSize = 0;

    if (op == 0x0f) {
        if (i >= max)
            return false;

        uint8_t op2 = p[i++];
        out.twoByte = true;
        out.opcode = op2;

        if (op2 == 0x0b) {
            out.isTrap = true;
            out.length = i;
            return true;
        }
        if (op2 >= 0x80 && op2 <= 0x8f) {
            out.isConditional = true;
            immSize = 4;
        } else if (op2 >= 0x70 && op2 <= 0x73) {
            hasModrm = true;
            immSize = 1;
        } else if (op2 == 0xc2 || op2 == 0xc4 || op2 == 0xc5 || op2 == 0xc6) {
            hasModrm = true;
            immSize = 1;
        } else if (op2 == 0xba) {
            hasModrm = true;
            immSize = 1;
        } else if (op2 == 0xa4 || op2 == 0xac) {
            hasModrm = true;
            immSize = 1;
        } else if (twoByteModrm(op2)) {
            hasModrm = true;
        } else {
            return false;
        }
    } else {
        out.opcode = op;

        switch (op) {
            case 0xc3:
            case 0xcb:
                out.isRet = true;
                out.length = i;
                return true;
            case 0xc2:
            case 0xca:
                if (i + 2 > max)
                    return false;
                std::memcpy(&out.imm, p + i, 2);
                out.isRet = true;
                out.length = i + 2;
                return true;
            case 0x90:
            case 0x98:
            case 0x99:
            case 0xc9:
            case 0x9c:
            case 0x9d:
                out.length = i;
                return true;
            case 0xcc:
            case 0xf4:
                out.isTrap = true;
                out.length = i;
                return true;
            case 0xe8: {
                if (i + 4 > max)
                    return false;

                int32_t rel;
                std::memcpy(&rel, p + i, 4);
                out.isCall = true;
                out.relTarget = static_cast<int64_t>(i + 4) + rel;
                out.length = i + 4;
                return true;
            }
            case 0xe9: {
                if (i + 4 > max)
                    return false;

                int32_t rel;
                std::memcpy(&rel, p + i, 4);
                out.isJmp = true;
                out.relTarget = static_cast<int64_t>(i + 4) + rel;
                out.length = i + 4;
                return true;
            }
            case 0xeb:
                if (i + 1 > max)
                    return false;

                out.isJmp = true;
                out.relTarget = static_cast<int64_t>(i + 1) + static_cast<int8_t>(p[i]);
                out.length = i + 1;
                return true;
            default:
                break;
        }

        if (op >= 0x50 && op <= 0x5f) {
            out.length = i;
            return true;
        }

        if (op >= 0x70 && op <= 0x7f) {
            out.isConditional = true;
            immSize = 1;
        } else if (op >= 0xb8 && op <= 0xbf) {
            immSize = out.rexW ? 8 : (pfx66 ? 2 : 4);
        } else if (op >= 0xb0 && op <= 0xb7) {
            immSize = 1;
        } else if (op == 0x68) {
            immSize = pfx66 ? 2 : 4;
        } else if (op == 0x6a) {
            immSize = 1;
        } else if (op == 0xa8) {
            immSize = 1;
        } else if (op == 0xa9) {
            immSize = pfx66 ? 2 : 4;
        } else if ((op & 0xc7) == 0x04) {
            immSize = 1;
        } else if ((op & 0xc7) == 0x05) {
            immSize = pfx66 ? 2 : 4;
        } else if (oneByteModrm(op)) {
            hasModrm = true;

            switch (op) {
                case 0x80:
                case 0x83:
                case 0x6b:
                case 0xc0:
                case 0xc1:
                case 0xc6:
                    immSize = 1;
                    break;
                case 0x81:
                case 0x69:
                case 0xc7:
                    immSize = pfx66 ? 2 : 4;
                    break;
                default:
                    break;
            }
        } else {
            return false;
        }
    }

    if (hasModrm) {
        if (i >= max)
            return false;

        uint8_t modrm = p[i++];
        out.mod = modrm >> 6;
        out.reg = ((modrm >> 3) & 7) | (rexR ? 8 : 0);

        uint8_t rm = modrm & 7;
        out.modrmRm = rm | (rexB ? 8 : 0);

        if (!out.twoByte && (op == 0xf6 || op == 0xf7)) {
            uint8_t ext = (modrm >> 3) & 7;
            if (ext == 0 || ext == 1)
                immSize = (op == 0xf6) ? 1 : (pfx66 ? 2 : 4);
        }

        if (out.mod == 3) {
        } else if (rm == 4) {
            if (i >= max)
                return false;

            uint8_t sibByte = p[i++];
            out.sib = true;

            uint8_t sbase = sibByte & 7;
            int dispSize = 0;
            if (out.mod == 0)
                dispSize = (sbase == 5) ? 4 : 0;
            else if (out.mod == 1)
                dispSize = 1;
            else
                dispSize = 4;

            if (dispSize) {
                if (i + static_cast<size_t>(dispSize) > max)
                    return false;

                readDisp(p + i, dispSize, out.disp);
                i += static_cast<size_t>(dispSize);
            }

            out.mem = true;
        } else if (rm == 5 && out.mod == 0) {
            if (i + 4 > max)
                return false;

            int32_t d;
            std::memcpy(&d, p + i, 4);
            out.disp = d;
            i += 4;
            out.mem = true;
            out.rip = true;
        } else {
            int dispSize = 0;
            if (out.mod == 1)
                dispSize = 1;
            else if (out.mod == 2)
                dispSize = 4;

            if (dispSize) {
                if (i + static_cast<size_t>(dispSize) > max)
                    return false;

                readDisp(p + i, dispSize, out.disp);
                i += static_cast<size_t>(dispSize);
            }

            out.mem = true;
            out.base = rm | (rexB ? 8 : 0);
        }
    }

    if (immSize) {
        if (i + static_cast<size_t>(immSize) > max)
            return false;

        uint64_t v = 0;
        std::memcpy(&v, p + i, immSize);
        out.imm = v;
        i += static_cast<size_t>(immSize);
    }

    if (out.isConditional) {
        int64_t rel = immSize == 1 ? static_cast<int8_t>(out.imm) : static_cast<int32_t>(out.imm);
        out.relTarget = static_cast<int64_t>(i) + rel;
    }
    out.length = i;
    return true;
}

static bool fieldLoad(const Insn& in) {
    if (in.twoByte) {
        switch (in.opcode) {
            case 0x10:
            case 0x28:
            case 0x6e:
            case 0xb6:
            case 0xb7:
            case 0xbe:
            case 0xbf:
                return true;
            default:
                return false;
        }
    }

    switch (in.opcode) {
        case 0x8a:
        case 0x8b:
        case 0x8d:
        case 0x63:
            return true;
        default:
            return false;
    }
}

bool writes(const Insn& in, uint8_t reg) {
    if (in.isRet || in.isCall || in.isJmp || in.isConditional || in.isTrap)
        return true;

    if (in.twoByte) {
        if (in.opcode == 0x1e || in.opcode == 0x1f)
            return false;
        if (in.opcode == 0xb6 || in.opcode == 0xb7 || in.opcode == 0xbe || in.opcode == 0xbf || in.opcode == 0xaf || (in.opcode >= 0x40 && in.opcode <= 0x4f))
            return in.reg == reg;
        if (in.opcode == 0x10 || in.opcode == 0x11 || in.opcode == 0x28 || in.opcode == 0x29 || in.opcode == 0x6e)
            return false;
        return true;
    }

    if (in.opcode >= 0x50 && in.opcode <= 0x57)
        return reg == 4;
    if (in.opcode >= 0x58 && in.opcode <= 0x5f)
        return reg == 4 || reg == ((in.opcode & 7) | (in.rexB ? 8 : 0));
    if (in.opcode >= 0xb0 && in.opcode <= 0xbf)
        return reg == ((in.opcode & 7) | (in.rexB ? 8 : 0));

    switch (in.opcode) {
        case 0x8a: case 0x8b: case 0x8d: case 0x63: case 0x69: case 0x6b:
            return in.reg == reg;
        case 0x88: case 0x89: case 0xc6: case 0xc7:
            return in.mod == 3 && in.modrmRm == reg;
        case 0x80: case 0x81: case 0x83:
            return (in.reg & 7) != 7 && in.mod == 3 && in.modrmRm == reg;
        case 0x38: case 0x39: case 0x3a: case 0x3b: case 0x84: case 0x85:
        case 0x90:
            return false;
        case 0xc9:
            return reg == 4 || reg == 5;
        default:
            return true;
    }
}

Accessor accessor(const uint8_t* buf, size_t size, const Context* context) {
    Accessor r;
    if (context && (!context->object || !context->size))
        return r;
    size_t at = 0;
    std::array<std::optional<uint64_t>, 16> values{};
    std::optional<bool> zero;

    for (int step = 0; step < 64 && at < size; ++step) {
        Insn in;
        if (!decode(buf + at, size - at, in))
            return r;

        if (in.isConditional) {
            if (!context || !zero || (in.opcode & 0xfe) != (in.twoByte ? 0x84 : 0x74))
                return r;
            bool take = (in.opcode & 1) ? !*zero : *zero;
            auto next = take ? static_cast<int64_t>(at) + in.relTarget
                             : static_cast<int64_t>(at + in.length);
            if (next < 0 || static_cast<uint64_t>(next) >= size)
                return r;
            at = static_cast<size_t>(next);
            continue;
        }
        if (in.isRet) {
            if (context && r.step == Step::Field)
                r.clean = true;
            return r;
        }
        if (in.isCall || in.isJmp || in.isTrap || (!in.twoByte && in.opcode == 0xff))
            return r;

        if (in.mem && !in.rip && !in.sib && (in.base == REG_RDI || in.base == REG_RSI) && fieldLoad(in)) {
            if (r.step == Step::None) {
                r.step = Step::Field;
                r.disp = in.disp;
                r.thisReg = in.base;
            }
            if (context) {
                if (in.base != REG_RDI || in.twoByte || in.opcode != 0x8b || in.reg == REG_RDI || in.reg == REG_RSI)
                    return r;
                auto offset = context->thisOffset + r.adjRdi + in.disp;
                size_t width = in.rexW ? 8 : (in.operand16 ? 2 : 4);
                if (offset < 0 || static_cast<uint64_t>(offset) > context->size || width > context->size - static_cast<size_t>(offset))
                    return r;
                uint64_t value = 0;
                std::memcpy(&value, context->object + offset, width);
                values[in.reg] = value;
                at += in.length;
                continue;
            }

            size_t j = at + in.length;
            for (int k = 0; k < 10 && j < size; ++k) {
                Insn nx;
                if (!decode(buf + j, size - j, nx))
                    break;
                if (nx.isConditional || nx.isTrap)
                    break;
                if (nx.isRet) {
                    r.clean = true;
                    break;
                }
                if (nx.isJmp) {
                    r.clean = true;
                    break;
                }
                if (!nx.twoByte && nx.opcode == 0xff && (nx.reg & 7) == 4) {
                    r.clean = true;
                    break;
                }
                if (nx.isCall)
                    break;
                if (!nx.twoByte && nx.opcode == 0xff && (nx.reg & 7) == 2)
                    break;
                j += nx.length;
            }
            return r;
        }

        if (context) {
            if (!in.twoByte && (in.opcode == 0x81 || in.opcode == 0x83) && (in.reg & 7) == 7 && in.mem && !in.rip && !in.sib && in.base == REG_RDI) {
                auto offset = context->thisOffset + r.adjRdi + in.disp;
                size_t width = in.rexW ? 8 : (in.operand16 ? 2 : 4);
                if (offset < 0 || static_cast<uint64_t>(offset) > context->size || width > context->size - static_cast<size_t>(offset))
                    return r;
                uint64_t value = 0;
                std::memcpy(&value, context->object + offset, width);
                int64_t imm = in.opcode == 0x83 ? static_cast<int8_t>(in.imm)
                                              : static_cast<int32_t>(in.imm);
                if (in.rexW)
                    zero = value == static_cast<uint64_t>(imm);
                else if (in.operand16)
                    zero = static_cast<uint16_t>(value) == static_cast<uint16_t>(imm);
                else
                    zero = static_cast<uint32_t>(value) == static_cast<uint32_t>(imm);
            } else if (!in.twoByte && in.opcode == 0x85 && in.mod == 3 &&
                       values[in.reg] && values[in.modrmRm]) {
                auto value = *values[in.reg] & *values[in.modrmRm];
                if (in.rexW)
                    zero = value == 0;
                else if (in.operand16)
                    zero = static_cast<uint16_t>(value) == 0;
                else
                    zero = static_cast<uint32_t>(value) == 0;
            } else if (!in.twoByte && (in.opcode == 0x89 || in.opcode == 0x8b ||
                       (in.opcode >= 0x50 && in.opcode <= 0x5f) || in.opcode == 0x90 || in.opcode == 0xc9)) {
            } else {
                zero.reset();
            }
            for (uint8_t reg = 0; reg < values.size(); ++reg) {
                if (writes(in, reg))
                    values[reg].reset();
            }
        }

        if (!in.twoByte && (in.opcode == 0x81 || in.opcode == 0x83) && in.rexW && in.mod == 3 && (in.modrmRm == REG_RDI || in.modrmRm == REG_RSI)) {
            int64_t imm = (in.opcode == 0x83)
                ? static_cast<int64_t>(static_cast<int8_t>(in.imm))
                : static_cast<int64_t>(static_cast<int32_t>(in.imm));
            uint8_t ext = in.reg & 7;
            if (ext != 0 && ext != 5 && ext != 7)
                return r;
            int64_t delta = (ext == 0) ? imm : (ext == 5 ? -imm : 0);
            if (in.modrmRm == REG_RDI)
                r.adjRdi += delta;
            else
                r.adjRsi += delta;
        } else if (writes(in, REG_RDI) || writes(in, REG_RSI)) {
            return r;
        }

        if (in.isJmp || in.isRet || in.isCall)
            return r;

        at += in.length;
    }

    return r;
}

bool facet(const uint8_t* buf, size_t size, uptr& out) {
    State initial;
    initial.pointers[REG_RDI] = 0;
    std::vector<State> pending{initial};
    std::optional<int64_t> result;
    size_t steps = 0;

    while (!pending.empty()) {
        auto state = pending.back();
        pending.pop_back();
        bool terminated = false;

        while (state.off < size) {
            if (++steps > 128)
                return false;
            Insn in;
            if (!decode(buf + state.off, size - state.off, in))
                return false;
            if (in.isRet) {
                auto value = state.pointers[0];
                if (!value || *value < 0 || *value >= 0x8000 || (result && *result != *value))
                    return false;
                result = value;
                terminated = true;
                break;
            }
            if (in.isTrap) {
                terminated = true;
                break;
            }
            if (in.isJmp || in.isConditional) {
                auto target = static_cast<int64_t>(state.off) + in.relTarget;
                if (target < 0 || static_cast<uint64_t>(target) >= size)
                    return false;
                auto branch = state;
                branch.off = static_cast<size_t>(target);
                pending.push_back(branch);
                if (in.isJmp) {
                    terminated = true;
                    break;
                }
            }
            if (!in.twoByte && in.opcode == 0xff && (in.reg & 7) != 2)
                return false;

            uint8_t dest = 0xff;
            std::optional<int64_t> value;
            if (in.rexW && !in.twoByte) {
                if ((in.opcode == 0x89 || in.opcode == 0x8b) && in.mod == 3) {
                    dest = in.opcode == 0x89 ? in.modrmRm : in.reg;
                    auto source = in.opcode == 0x89 ? in.reg : in.modrmRm;
                    value = state.pointers[source];
                } else if (in.opcode == 0x8d && in.mem && !in.rip && !in.sib) {
                    dest = in.reg;
                    if (state.pointers[in.base])
                        value = *state.pointers[in.base] + in.disp;
                } else if ((in.opcode == 0x81 || in.opcode == 0x83) && in.mod == 3 &&
                           ((in.reg & 7) == 0 || (in.reg & 7) == 5)) {
                    dest = in.modrmRm;
                    int64_t imm = in.opcode == 0x83 ? static_cast<int8_t>(in.imm)
                                                  : static_cast<int32_t>(in.imm);
                    if (state.pointers[dest])
                        value = *state.pointers[dest] + ((in.reg & 7) == 0 ? imm : -imm);
                } else if (in.opcode == 0x05 || in.opcode == 0x2d) {
                    dest = 0;
                    int64_t imm = static_cast<int32_t>(in.imm);
                    if (state.pointers[0])
                        value = *state.pointers[0] + (in.opcode == 0x05 ? imm : -imm);
                }
            }

            for (uint8_t reg = 0; reg < state.pointers.size(); ++reg) {
                if (!in.isConditional && x86::writes(in, reg))
                    state.pointers[reg].reset();
            }
            if (dest != 0xff)
                state.pointers[dest] = value;
            state.off += in.length;
        }
        if (!terminated)
            return false;
    }

    if (!result)
        return false;
    out = static_cast<uptr>(*result);
    return true;
}

}
