#include "dm.hpp"
#include <algorithm>
#include <cstring>

namespace text {

std::vector<uintptr_t> strings(const std::string& wanted) {
    std::vector<uintptr_t> found;
    auto size = wanted.size() + 1;
    if (size > 0x100)
        return found;

    if (arch::isX86()) {
        for (const auto& chunk : x86::textChunks()) {
            for (size_t i = 0; i < chunk.owned && i + size <= chunk.bytes.size(); ++i) {
                if (!std::memcmp(chunk.bytes.data() + i, wanted.data(), wanted.size()) && chunk.bytes[i + wanted.size()] == 0)
                    found.push_back(chunk.start + i);
            }
        }
        return found;
    }

    for (const auto& seg : memory::segments) {
        if (seg.name != "__TEXT")
            continue;
        for (size_t at = 0; at < seg.size; at += 0x10000) {
            auto length = std::min<size_t>(0x10000 + size - 1, seg.size - at);
            std::vector<char> bytes(length);
            if (!memory::read(seg.start + at, bytes.data(), bytes.size()))
                continue;
            for (size_t i = 0; i < 0x10000 && i + size <= bytes.size(); ++i) {
                if (!std::memcmp(bytes.data() + i, wanted.data(), wanted.size()) && bytes[i + wanted.size()] == 0)
                    found.push_back(seg.start + at + i);
            }
        }
    }

    return found;
}

}
