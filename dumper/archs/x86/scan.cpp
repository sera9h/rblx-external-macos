#include "dm.hpp"
#include <cstring>
#include <algorithm>

namespace x86 {

static std::vector<TextChunk> chunks;
static std::vector<RipLea> references;
static bool scanned = false;

void resetScans() {
    chunks.clear();
    references.clear();
    scanned = false;
    resetProperties();
}

static void scanText() {
    if (scanned)
        return;
    scanned = true;

    for (const auto& seg : memory::segments) {
        if (seg.name != "__TEXT")
            continue;
        for (size_t at = 0; at < seg.size; at += 0x10000) {
            TextChunk chunk{seg.start + at, {}, std::min<size_t>(0x10000, seg.size - at)};
            chunk.bytes.resize(std::min<size_t>(0x10100, seg.size - at));
            if (!memory::read(chunk.start, chunk.bytes.data(), chunk.bytes.size()))
                continue;
            for (size_t i = 0; i < chunk.owned && i + 7 <= chunk.bytes.size(); ++i) {
                auto p = chunk.bytes.data() + i;
                if ((p[0] & 0xf8) != 0x48 || p[1] != 0x8d || (p[2] & 0xc7) != 5)
                    continue;
                Insn in;
                if (!decode(p, chunk.bytes.size() - i, in) || !in.rip)
                    continue;
                auto addr = chunk.start + i;
                references.push_back({addr, addr + in.length + in.disp, in.reg, chunks.size(), i});
            }
            chunks.push_back(std::move(chunk));
        }
    }
}

const std::vector<TextChunk>& textChunks() {
    scanText();
    return chunks;
}

const std::vector<RipLea>& ripLeas() {
    scanText();
    return references;
}

std::vector<uptr> textStrings(const std::string& wanted) {
    return text::strings(wanted);
}

std::vector<uptr> textReferences(uptr target) {
    std::vector<uptr> out;
    for (const auto& ref : ripLeas()) {
        if (ref.target == target)
            out.push_back(ref.address);
    }
    return out;
}

}
