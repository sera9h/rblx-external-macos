#include "dm.hpp"
#include <cstring>
#include <algorithm>

namespace x86 {

void log() {
    const char message[] = "CGAssociateMouseAndMouseCursorPosition() failed, error code is %i"; // yes i'm using a error message to find the func addr

    auto text = dump::one(x86::textStrings(message));

    auto base = memory::base();
    std::vector<uptr> found;

    for (const auto& ref : x86::ripLeas()) {
        if (ref.target != text)
            continue;
        const auto& chunk = x86::textChunks()[ref.chunk];
        const auto& bytes = chunk.bytes;
        x86::Insn lea;
        if (!x86::decode(bytes.data() + ref.offset, bytes.size() - ref.offset, lea))
            continue;
        size_t i = ref.offset;
        bool channel = false;
        size_t p = i + lea.length;
        for (int step = 0; step < 10 && p < bytes.size(); ++step) {
            x86::Insn in;
            if (!x86::decode(bytes.data() + p, bytes.size() - p, in))
                break;

            if (in.opcode == 0xbf && !in.twoByte && !in.rexW && in.imm == 3)
                channel = true;

            if (in.isCall && channel) {
                uptr fn = chunk.start + p + static_cast<uptr>(in.relTarget);
                if (memory::inImage(fn))
                    found.push_back(fn - base);
                break;
            }

            if (in.isRet || in.isJmp || in.isConditional)
                break;
            p += in.length;
        }
    }

    dump::add("LogService::Print", dump::one(found));
}

}
