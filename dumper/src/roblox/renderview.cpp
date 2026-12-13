#include "dm.hpp"
#include <algorithm>
#include <cstring>
#include <set>

namespace renderview {

static uintptr_t arm() {
    std::set<uintptr_t> found;

    for (const auto& seg : memory::segments) {
        if (seg.name != "__TEXT")
            continue;

        for (size_t at = 0; at < seg.size; at += 0x10000) {
            auto size = std::min<size_t>(0x10000 + 36, seg.size - at);
            std::vector<uint32_t> words(size / sizeof(uint32_t));
            if (!memory::read(seg.start + at, words.data(), words.size() * sizeof(uint32_t)))
                continue;

            for (size_t i = 0; i + 8 < words.size() && i * sizeof(uint32_t) < 0x10000; ++i) {
                if ((words[i] & 0xffc003ff) != 0x3900001f || (words[i + 1] & 0xffc003ff) != 0x39400008 || words[i + 2] != 0x52000029 || words[i + 3] != 0x0a080128 || (words[i + 4] & 0xffc003ff) != 0x39000008 || (words[i + 5] & 0xffc003ff) != 0x39400008 || words[i + 6] != 0x0a080128 || (words[i + 7] & 0xffc003ff) != 0x39000008 || words[i + 8] != 0xd65f03c0)
                    continue;
                auto first = (words[i + 1] >> 10) & 0xfff;
                auto second = (words[i + 5] >> 10) & 0xfff;
                if (first != ((words[i + 4] >> 10) & 0xfff) || second != ((words[i + 7] >> 10) & 0xfff) || second != first + 1)
                    continue;

                auto off = (words[i] >> 10) & 0xfff;
                uint8_t value = 0;
                if (off > 0 && off < 0x1000 && memory::read(dump::view + off, &value, sizeof(value)) && value <= 1)
                    found.insert(off);
            }
        }
    }

    return dump::one(std::vector<uintptr_t>(found.begin(), found.end()));
}

static uintptr_t intel() {
    std::set<uintptr_t> found;

    for (const auto& chunk : x86::textChunks()) {
        for (size_t i = 0; i < chunk.owned && i + 27 <= chunk.bytes.size(); ++i) {
            auto p = chunk.bytes.data() + i;
            if (p[0] != 0xc6 || p[1] != 0x87 || p[6] != 0 || std::memcmp(p + 7, "\x40\x80\xf6\x01\x40\x20\xb7", 7) || std::memcmp(p + 18, "\x40\x20\xb7", 3) || p[25] != 0x5d || p[26] != 0xc3)
                continue;

            uint32_t off = 0;
            uint32_t first = 0;
            uint32_t second = 0;
            std::memcpy(&off, p + 2, sizeof(off));
            std::memcpy(&first, p + 14, sizeof(first));
            std::memcpy(&second, p + 21, sizeof(second));
            if (second != first + 1)
                continue;

            uint8_t value = 0;
            if (off > 0 && off < 0x1000 && memory::read(dump::view + off, &value, sizeof(value)) && value <= 1)
                found.insert(off);
        }
    }

    return dump::one(std::vector<uintptr_t>(found.begin(), found.end()));
}

void scan() {
    auto visualEngine = dump::pointer(dump::view, dump::engine, 0x100);
    auto lightingValid = arch::isX86() ? intel() : arm();

    dump::add("RenderView::LightingValid", lightingValid);
    dump::add("RenderView::VisualEngine", visualEngine);
}

}
