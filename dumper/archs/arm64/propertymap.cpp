#include "dm.hpp"
#include <algorithm>
#include <cstring>
#include <set>

namespace arm64::propertymap {

using ::propertymap::Layout;
using ::propertymap::add;
using ::propertymap::plsValid;

static int64_t signedImm(uint32_t value, unsigned bits) {
    return (value & (1u << (bits - 1))) ? int64_t(value) - (int64_t(1) << bits) : value;
}

static bool load(uint32_t op, unsigned size, uint8_t& reg, uint8_t& base, uptr& offset) {
    unsigned shift = 0;
    while ((1u << shift) < size)
        ++shift;

    if ((op & 0xffc00000) == (0x39400000 | (shift << 30))) {
        offset = ((op >> 10) & 0xfff) * size;
    } else if ((op & 0xffe00c00) == (0x38400000 | (shift << 30))) {
        auto disp = signedImm((op >> 12) & 0x1ff, 9);
        if (disp < 0)
            return false;

        offset = static_cast<uptr>(disp);
    } else {
        return false;
    }

    reg = op & 31;
    base = (op >> 5) & 31;

    return true;
}

static uptr call(uint32_t op, uptr pc) {
    return (op & 0xfc000000) == 0x94000000 ? pc + signedImm(op & 0x3ffffff, 26) * 4 : 0;
}

static std::vector<uint32_t> code(uptr start, size_t limit) {
    for (const auto& seg : memory::segments) {
        if (seg.name != "__TEXT" || start < seg.start || start - seg.start >= seg.size || start % 4)
            continue;

        auto size = std::min(limit, seg.size - (start - seg.start));
        std::vector<uint32_t> words(size / 4);
        if (words.empty() || !memory::read(start, words.data(), words.size() * 4))
            return {};

        auto ret = std::find(words.begin(), words.end(), 0xd65f03c0);
        if (ret != words.end())
            words.erase(ret + 1, words.end());

        return words;
    }

    return {};
}

static bool lookup(uptr fn, Layout& layout, uptr& mapLookup) {
    auto words = code(fn, 0x100);

    for (size_t i = 0; i + 5 < words.size(); ++i) {
        auto add = words[i];
        if ((add & 0xffc003ff) != 0x91000000)
            continue;

        for (size_t j = i + 1; j < std::min(words.size(), i + 5); ++j) {
            auto target = call(words[j], fn + j * 4);
            if (!target)
                continue;

            for (size_t k = j + 1; k + 1 < std::min(words.size(), j + 7); ++k) {
                uint8_t reg, base;
                uptr offset;

                if (!load(words[k], 4, reg, base, offset) || base != 0)
                    continue;

                if ((words[k + 1] & 0xff00001f) != (0x34000000 | reg))
                    continue;

                auto branch = int64_t(k + 1) + signedImm((words[k + 1] >> 5) & 0x7ffff, 19);
                if (branch < 0 || static_cast<size_t>(branch) >= words.size() || words[branch] != 0xf9400000)
                    continue;

                layout.propertyMap = (add >> 10) & 0xfff;
                layout.entryState = offset;
                mapLookup = target;

                return layout.propertyMap > 0 && offset > 0;
            }
        }
    }

    return false;
}

static bool mapLayout(uptr fn, Layout& layout, uptr& hashLookup) {
    auto words = code(fn, 0x100);

    for (size_t i = 0; i < words.size(); ++i) {
        auto add = words[i];
        if ((add & 0xffe0001f) != 0x8b200000 || ((add >> 13) & 7) != 2)
            continue;

        auto entriesReg = (add >> 5) & 31;
        auto indexReg = (add >> 16) & 31;
        auto shift = (add >> 10) & 7;
        if (shift < 3 || shift > 6)
            continue;

        for (size_t j = 0; j < i; ++j) {
            auto pair = words[j];
            if ((pair & 0xffc00000) != 0xa9400000)
                continue;

            auto first = pair & 31;
            auto second = (pair >> 10) & 31;
            auto base = (pair >> 5) & 31;

            if (entriesReg != first && entriesReg != second)
                continue;

            auto disp = signedImm((pair >> 15) & 0x7f, 7) * 8;
            if (disp < 0)
                continue;

            for (size_t k = j + 1; k + 1 < i; ++k) {
                uint8_t maskReg, maskBase;
                uptr maskOffset;

                if (!load(words[k], 4, maskReg, maskBase, maskOffset) || maskBase != base)
                    continue;

                auto andOp = words[k + 1];
                if ((andOp & 0xffe0fc1f) != (0x0a000000 | indexReg))
                    continue;

                if (((andOp >> 5) & 31) != maskReg && ((andOp >> 16) & 31) != maskReg)
                    continue;

                layout.entries = static_cast<uptr>(disp) + (entriesReg == second ? 8 : 0);
                layout.entrySize = uptr(1) << shift;
                layout.mask = maskOffset;

                for (size_t n = 0; n < j; ++n) {
                    auto target = call(words[n], fn + n * 4);
                    if (target) {
                        hashLookup = target;
                        return layout.entryState + 4 <= layout.entrySize;
                    }
                }
            }
        }
    }

    return false;
}

static bool propertyName(uptr fn, const Layout& layout, uptr& name) {
    auto words = code(fn, 0x400);

    for (size_t i = 0; i + 4 < words.size(); ++i) {
        uint8_t entriesReg, base;
        uptr offset;

        if (!load(words[i], 8, entriesReg, base, offset) || offset != layout.entries)
            continue;

        auto scale = words[i + 2];
        if ((scale & 0xffc00000) != 0xd3400000 || ((scale >> 10) & 63) != 31)
            continue;

        auto shift = 64 - ((scale >> 16) & 63);
        if (shift >= 64 || (uptr(1) << shift) != layout.entrySize)
            continue;

        auto entry = words[i + 3];
        if ((entry & 0xffe0fc00) != 0xf8606800 || ((entry >> 5) & 31) != entriesReg || ((entry >> 16) & 31) != (scale & 31))
            continue;

        uint8_t nameReg, propReg;
        if (load(words[i + 4], 8, nameReg, propReg, offset) && propReg == (entry & 31) && offset < 0x100) {
            name = offset;
            return true;
        }
    }

    return false;
}

static std::vector<uptr> references() {
    constexpr char message[] = "%s is not a scriptable property.";
    std::vector<uptr> refs;
    for (auto string : text::strings(message)) {
        auto found = textReferences(string);
        refs.insert(refs.end(), found.begin(), found.end());
    }
    return refs;
}

void scan() {
    memory::cache(true);
    std::vector<Layout> found;

    for (auto ref : references()) {
        std::vector<uint32_t> words(0x1000 / 4);
        if (!memory::read(ref - 0x1000, words.data(), 0x1000))
            continue;

        for (size_t i = 0; i + 1 < words.size(); ++i) {
            uint8_t reg, base;
            uptr offset;

            if (!load(words[i], 2, reg, base, offset) || base != 0 || offset > 0x1000)
                continue;

            auto branch = words[i + 1];
            if ((branch & 0x7f00001f) != (0x36000000 | reg))
                continue;

            auto target = ref - 0x1000 + (i + 1) * 4 + signedImm((branch >> 5) & 0x3fff, 14) * 4;
            auto bit = ((branch >> 19) & 31) | ((branch >> 26) & 32);
            if (target > ref || ref - target > 0x40 || bit >= 16)
                continue;

            for (size_t j = i; j > 0 && i - j < 8; --j) {
                auto fn = call(words[j - 1], ref - 0x1000 + (j - 1) * 4);
                if (!fn)
                    continue;

                Layout layout;
                layout.scriptable = offset;
                layout.scriptableBit = uptr(1) << bit;
                uptr mapLookup = 0;
                uptr hashLookup = 0;

                if (lookup(fn, layout, mapLookup) && mapLayout(mapLookup, layout, hashLookup) && propertyName(hashLookup, layout, layout.name) && plsValid(dump::game, layout) && plsValid(instance::findFirstChild(dump::game, "Workspace"), layout) && std::find(found.begin(), found.end(), layout) == found.end())
                    found.push_back(layout);

                break;
            }
        }
    }

    memory::cache(false);
    if (found.size() != 1)
        dump::couldntFind();

    add(found.front());
}

}
