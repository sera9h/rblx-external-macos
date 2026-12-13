#include "dm.hpp"
#include <cstring>
#include <CommonCrypto/CommonDigest.h>
#include <zstd.h>
#define XXH_INLINE_ALL
#include "xxhash.h"

namespace script {

static std::string readbytecode(uptr inst) {
    auto name = instance::className(inst);
    uptr offset = 0;

    if (name == "ModuleScript")
        offset = Offsets::ModuleScript::Bytecode;
    else if (name == "LocalScript" || name == "Script")
        offset = Offsets::LocalScript::Bytecode;
    else
        return {};

    auto shared = bytecode(inst, offset, 0x1000000);
    if (!shared)
        return {};

    auto data = memory::read<uptr>(shared + Offsets::SharedString::Data);
    auto size = memory::read<uptr>(shared + Offsets::SharedString::Size);
    if (!memory::valid(data) || !size || size > 0x1000000)
        return {};

    std::string packed(size, '\0');
    if (!memory::read(data, packed.data(), size))
        return {};

    return packed;
}

std::string getscripthash(uptr inst) {
    auto data = readbytecode(inst);
    if (data.empty())
        return {};

    unsigned char hash[CC_SHA384_DIGEST_LENGTH];
    CC_SHA384(data.data(), static_cast<CC_LONG>(data.size()), hash);
    const char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(sizeof(hash) * 2);

    for (auto byte : hash) {
        out += hex[byte >> 4];
        out += hex[byte & 15];
    }

    return out;
}

std::string getbytecode(uptr inst) {
    auto packed = readbytecode(inst);
    auto size = packed.size();
    if (size < 8)
        return {};

    const char magic[] = "RSB1";
    uint8_t key[4];
    for (size_t i = 0; i < 4; i++)
        key[i] = static_cast<uint8_t>((static_cast<uint8_t>(packed[i]) ^ magic[i]) - i * 41);

    for (size_t i = 0; i < size; i++)
        packed[i] ^= static_cast<uint8_t>(key[i % 4] + i * 41);

    uint32_t hash = 0;
    memcpy(&hash, key, sizeof(hash));
    if (packed.compare(0, 4, magic, 4) != 0 || XXH32(packed.data(), packed.size(), 42) != hash)
        return {};

    uint32_t len = 0;
    memcpy(&len, packed.data() + 4, sizeof(len));
    if (!len || len > 0x1000000)
        return {};

    std::string out(len, '\0');
    auto result = ZSTD_decompress(out.data(), out.size(), packed.data() + 8, packed.size() - 8);
    if (ZSTD_isError(result) || result != out.size())
        return {};

    return out;
}

}
