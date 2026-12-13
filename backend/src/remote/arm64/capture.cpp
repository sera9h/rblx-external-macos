#include "dm.hpp"
#include "remote.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__arm64__)

namespace remote::target {

#define cB __attribute__((section("__TEXT,__cap_body,regular,pure_instructions"), noinline, used, no_stack_protector))
#define cI __attribute__((always_inline)) static inline
#define cM __attribute__((always_inline)) inline

extern "C" const uint8_t bodyStart[] __asm("section$start$__TEXT$__cap_body");
extern "C" const uint8_t bodyEnd[] __asm("section$end$__TEXT$__cap_body");

static constexpr uint8_t start[] = {
    // this loads the context and checks the filter
    0x09, 0x06, 0x00, 0x58, 0x2a, 0x09, 0x40, 0xf9, 0x6a, 0x00, 0x00, 0xb4, 0x1f, 0x00, 0x0a, 0xeb,
    0x21, 0x05, 0x00, 0x54,
    // this tracks active calls
    0x2a, 0x21, 0x00, 0x91, 0x4b, 0x7d, 0x5f, 0xc8, 0x6b, 0x05, 0x00, 0x91, 0x4b, 0x7d, 0x0c, 0xc8,
    0xac, 0xff, 0xff, 0x35,
    // this saves the registers
    0xff, 0x83, 0x03, 0xd1, 0xfd, 0x7b, 0x00, 0xa9, 0xfd, 0x03, 0x00, 0x91, 0xe0, 0x07, 0x01, 0xa9,
    0xe2, 0x0f, 0x02, 0xa9, 0xe4, 0x17, 0x03, 0xa9, 0xe6, 0x1f, 0x04, 0xa9, 0xe8, 0x27, 0x05, 0xa9,
    0xe0, 0x07, 0x03, 0xad, 0xe2, 0x0f, 0x04, 0xad, 0xe4, 0x17, 0x05, 0xad, 0xe6, 0x1f, 0x06, 0xad,
    // this calls the record code
    0x50, 0xfd, 0xff, 0x10, 0x31, 0x0d, 0x40, 0xf9, 0x10, 0x02, 0x11, 0x8b, 0xe0, 0x03, 0x09, 0xaa,
    0xe1, 0x0b, 0x41, 0xa9, 0xe3, 0x13, 0x40, 0xf9, 0x00, 0x02, 0x3f, 0xd6,
    // this restores the registers
    0xe6, 0x1f, 0x46, 0xad, 0xe4, 0x17, 0x45, 0xad, 0xe2, 0x0f, 0x44, 0xad, 0xe0, 0x07, 0x43, 0xad,
    0xe8, 0x27, 0x45, 0xa9, 0xe6, 0x1f, 0x44, 0xa9, 0xe4, 0x17, 0x43, 0xa9, 0xe2, 0x0f, 0x42, 0xa9,
    0xe0, 0x07, 0x41, 0xa9, 0xfd, 0x7b, 0x40, 0xa9, 0xff, 0x83, 0x03, 0x91,
    // this marks the call as finished
    0x2a, 0x21, 0x00, 0x91, 0x4b, 0x7d, 0x5f, 0xc8, 0x6b, 0x05, 0x00, 0xd1, 0x4b, 0xfd, 0x0c, 0xc8,
    0xac, 0xff, 0xff, 0x35,
    // this runs the original function
    0x30, 0x01, 0x40, 0xf9, 0x00, 0x02, 0x1f, 0xd6, 0x1f, 0x20, 0x03, 0xd5,
    // this is replaced with the hook context
    0x59, 0x45, 0x45, 0x4e, 0x00, 0x00, 0x00, 0x00,
};

// i needed to make a func that is separate from the validptr func in memory.cpp
cI bool validPtr(uintptr_t p) {
    return p >= 0x100000000ULL && p < 0x0001000000000000ULL;
}

cI bool aligned(uintptr_t p) {
    return validPtr(p) && ((p & 7ULL) == 0);
}

struct Writer;
cB static bool write(Writer& w, const void* src, uint64_t n);

struct Writer {
    uint8_t* data;
    uint64_t mask;
    uint64_t startPos;
    uint64_t pos;
    uint64_t limitPos;
    bool full;

    cM bool writeBytes(const void* src, uint64_t n) {
        return write(*this, src, n);
    }

    cM void writeAt(uint64_t at, const void* src, uint64_t n) {
        const auto* b = reinterpret_cast<const uint8_t*>(src);
        for (uint64_t i = 0; i < n; ++i)
            data[(at + i) & mask] = b[i];
    }

    cM bool writeU8(uint8_t v) {
        return write(*this, &v, sizeof(v));
    }

    cM bool writeU16(uint16_t v) {
        return write(*this, &v, sizeof(v));
    }

    cM bool writeU32(uint32_t v) {
        return write(*this, &v, sizeof(v));
    }

    cM bool writeU64(uint64_t v) {
        return write(*this, &v, sizeof(v));
    }
};

cB static bool write(Writer& w, const void* src, uint64_t n) {
    if (w.full || n > w.limitPos - w.pos) {
        w.full = true;
        return false;
    }

    const auto* b = reinterpret_cast<const uint8_t*>(src);
    for (uint64_t i = 0; i < n; ++i)
        w.data[(w.pos + i) & w.mask] = b[i];

    w.pos += n;
    return true;
}

cI bool readString(const structs::HookContext* ctx, uintptr_t addr, const uint8_t*& outPtr, uint64_t& outLen) {
    if (!validPtr(addr))
        return false;

    const auto* raw = reinterpret_cast<const uint8_t*>(addr);
    const uint8_t flag = raw[ctx->stringFlag];
    if (flag & 0x80u) {
        const uintptr_t data = *reinterpret_cast<const uintptr_t*>(addr);
        const uint64_t len = *reinterpret_cast<const uint64_t*>(addr + ctx->stringLength);
        if (len == 0) {
            outPtr = raw;
            outLen = 0;
            return true;
        }
        if (!validPtr(data) || len > (64ULL * 1024ULL * 1024ULL))
            return false;
        outPtr = reinterpret_cast<const uint8_t*>(data);
        outLen = len;
        return true;
    }
    if (flag > 22u)
        return false;

    outPtr = raw;
    outLen = flag;
    return true;
}

cI bool writeString(Writer& w, const uint8_t* ptr, uint64_t total) {
    const uint32_t total32 = total > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (uint32_t)total;
    const uint32_t cap32 = total32 > structs::MaxString ? structs::MaxString : total32;

    if (!w.writeU32(total32) || !w.writeU32(cap32))
        return false;

    return cap32 == 0 || w.writeBytes(ptr, cap32);
}

cI bool dataModel(const uint8_t* s, uint64_t len) {
    return len == 9 && s[0] == 'D' && s[1] == 'a' && s[2] == 't' && s[3] == 'a' && s[4] == 'M' && s[5] == 'o' && s[6] == 'd' && s[7] == 'e' && s[8] == 'l';
}

cI bool className(const structs::HookContext* ctx, uintptr_t inst, const uint8_t*& outPtr, uint64_t& outLen) {
    if (!aligned(inst))
        return false;

    const uintptr_t desc = *reinterpret_cast<const uintptr_t*>(inst + ctx->classDesc);
    if (!aligned(desc))
        return false;

    const uintptr_t nameStr = *reinterpret_cast<const uintptr_t*>(desc + ctx->className);
    return readString(ctx, nameStr, outPtr, outLen);
}

cI bool name(const structs::HookContext* ctx, uintptr_t inst, const uint8_t*& outPtr, uint64_t& outLen) {
    if (!aligned(inst))
        return false;

    const uintptr_t container = *reinterpret_cast<const uintptr_t*>(inst + ctx->nameContainer);
    if (!aligned(container))
        return false;

    return readString(ctx, container + ctx->name, outPtr, outLen);
}

cB static void path(Writer& w, const structs::HookContext* ctx, uintptr_t inst) {
    uintptr_t chain[structs::MaxPathDepth];
    uint32_t depth = 0;
    bool reached = false;
    uintptr_t cur = inst;

    while (aligned(cur) && depth < structs::MaxPathDepth) {
        const uint8_t* clsPtr = nullptr;
        uint64_t clsLen = 0;

        if (!className(ctx, cur, clsPtr, clsLen))
            break;

        if (dataModel(clsPtr, clsLen)) {
            reached = true;
            break;
        }

        chain[depth++] = cur;
        cur = *reinterpret_cast<const uintptr_t*>(cur + ctx->parent);
    }

    if (!reached) {
        w.writeU8(0);
        w.writeU8(0);
        return;
    }

    w.writeU8(1);
    w.writeU8((uint8_t)depth);

    for (uint32_t i = depth; i > 0; --i) {
        const uint8_t* segPtr = nullptr;
        uint64_t segLen = 0;

        if (!name(ctx, chain[i - 1], segPtr, segLen)) {
            w.writeU16(0);
            continue;
        }

        const uint16_t clamped = segLen > 256 ? 256 : (uint16_t)segLen;
        w.writeU16(clamped);
        if (clamped > 0)
            w.writeBytes(segPtr, clamped);
    }
}

cI void unknown(Writer& w, uintptr_t type, const uint8_t* payload) {
    w.writeU8((uint8_t)structs::ValueTag::Unknown);
    w.writeU64(type);
    w.writeBytes(payload, 64);
}

cB static void writeValue(Writer& w, const structs::HookContext* ctx, const uint8_t* variant, uint32_t depth) {
    if (w.full)
        return;

    if (depth >= structs::MaxDepth) {
        w.writeU8((uint8_t)structs::ValueTag::Truncated);
        return;
    }

    const uintptr_t type = *reinterpret_cast<const uintptr_t*>(variant);
    const uint8_t* payload = variant + 16;
    const auto& t = ctx->types;

    if (type == t.typeNull || type == 0) {
        w.writeU8((uint8_t)structs::ValueTag::Nil);
        return;
    }

    if (type == t.typeBool) {
        w.writeU8((uint8_t)structs::ValueTag::Bool);
        w.writeU8(payload[0]);
        return;
    }

    if (type == t.typeInt32) {
        w.writeU8((uint8_t)structs::ValueTag::Int32);
        w.writeBytes(payload, 4);
        return;
    }

    if (type == t.typeInt64) {
        w.writeU8((uint8_t)structs::ValueTag::Int64);
        w.writeBytes(payload, 8);
        return;
    }

    if (type == t.typeFloat) {
        w.writeU8((uint8_t)structs::ValueTag::Float);
        w.writeBytes(payload, 4);
        return;
    }

    if (type == t.typeDouble) {
        w.writeU8((uint8_t)structs::ValueTag::Double);
        w.writeBytes(payload, 8);
        return;
    }

    if (type == t.typeString || type == t.typeBinaryString || type == t.typeContentId) {
        const uint8_t* ptr = nullptr;
        uint64_t len = 0;

        if (readString(ctx, (uintptr_t)payload, ptr, len)) {
            w.writeU8((uint8_t)structs::ValueTag::String);
            writeString(w, ptr, len);
        } else {
            unknown(w, type, payload);
        }
        return;
    }

    if (type == t.typeBuffer) {
        const uintptr_t owner = *reinterpret_cast<const uintptr_t*>(variant + 8);
        const uintptr_t hdr = *reinterpret_cast<const uintptr_t*>(payload);

        if (owner != 0 && aligned(hdr)) {
            const uintptr_t begin = *reinterpret_cast<const uintptr_t*>(hdr);
            const uintptr_t end = *reinterpret_cast<const uintptr_t*>(hdr + 8);
            const uintptr_t cap = *reinterpret_cast<const uintptr_t*>(hdr + 16);
            if (cap >= end && end >= begin && (end - begin) <= (16ULL * 1024ULL * 1024ULL)) {
                const uint64_t total = end - begin;
                const uint32_t total32 = (uint32_t)total;
                const uint32_t cap32 = total32 > structs::MaxBuffer ? structs::MaxBuffer : total32;
                w.writeU8((uint8_t)structs::ValueTag::Buffer);
                w.writeU32(total32);
                w.writeU32(cap32);
                if (cap32 > 0 && validPtr(begin))
                    w.writeBytes(reinterpret_cast<const void*>(begin), cap32);
                return;
            }
        }

        unknown(w, type, payload);
        return;
    }

    if (type == t.typeArray) {
        const uintptr_t owner = *reinterpret_cast<const uintptr_t*>(variant + 8);
        const uintptr_t vec = *reinterpret_cast<const uintptr_t*>(payload);

        if (owner != 0 && aligned(vec)) {
            const uintptr_t begin = *reinterpret_cast<const uintptr_t*>(vec);
            const uintptr_t end = *reinterpret_cast<const uintptr_t*>(vec + 8);
            if (end >= begin && ((end - begin) % 80ULL) == 0 && (end - begin) <= (65536ULL * 80ULL) && (begin == end || aligned(begin))) {
                const uint32_t total = (uint32_t)((end - begin) / 80ULL);
                const uint32_t cap = total > structs::MaxItems ? structs::MaxItems : total;
                w.writeU8((uint8_t)structs::ValueTag::Array);
                w.writeU32(total);
                w.writeU32(cap);
                for (uint32_t i = 0; i < cap && !w.full; ++i)
                    writeValue(w, ctx, reinterpret_cast<const uint8_t*>(begin + (uintptr_t)i * 80ULL), depth + 1);
                return;
            }
        }

        unknown(w, type, payload);
        return;
    }

    if (type == t.typeDictionary) {
        const uintptr_t owner = *reinterpret_cast<const uintptr_t*>(variant + 8);
        const uintptr_t tbl = *reinterpret_cast<const uintptr_t*>(payload);

        if (owner != 0 && aligned(tbl)) {
            const uint64_t size = *reinterpret_cast<const uint64_t*>(tbl + 24);
            if (size <= 65536ULL) {
                const uint32_t total = (uint32_t)size;
                const uint32_t maxWalk = total > structs::MaxItems ? structs::MaxItems : total;
                uintptr_t head = *reinterpret_cast<const uintptr_t*>(tbl + 16);
                uint32_t actual = 0;
                uintptr_t scan = head;
                while (actual < maxWalk && aligned(scan)) {
                    ++actual;
                    scan = *reinterpret_cast<const uintptr_t*>(scan);
                }

                w.writeU8((uint8_t)structs::ValueTag::Dictionary);
                w.writeU32(total);
                w.writeU32(actual);

                uintptr_t node = head;
                for (uint32_t i = 0; i < actual && aligned(node) && !w.full; ++i) {
                    const uint8_t* namePtr = nullptr;
                    uint64_t nameLen = 0;
                    if (readString(ctx, node + 16, namePtr, nameLen))
                        writeString(w, namePtr, nameLen);
                    else {
                        w.writeU32(0xFFFFFFFFU);
                        w.writeU32(0);
                    }
                    writeValue(w, ctx, reinterpret_cast<const uint8_t*>(node + 40), depth + 1);
                    node = *reinterpret_cast<const uintptr_t*>(node);
                }
                return;
            }
        }

        unknown(w, type, payload);
        return;
    }

    if (type == t.typeInstance) {
        const uintptr_t obj = *reinterpret_cast<const uintptr_t*>(payload);
        w.writeU8((uint8_t)structs::ValueTag::Instance);
        w.writeU64(obj);
        path(w, ctx, obj);
        return;
    }

    if (type == t.typeObject) {
        const uintptr_t obj = *reinterpret_cast<const uintptr_t*>(payload);
        w.writeU8((uint8_t)structs::ValueTag::ObjectRef);
        w.writeU64(obj);
        return;
    }

    {
        auto inCode = [&](uintptr_t p) { return p >= ctx->textStart && p < ctx->textEnd; };
        uintptr_t fn = *reinterpret_cast<const uintptr_t*>(type + ctx->toString);
        if (!inCode(fn)) {
            const uintptr_t info = *reinterpret_cast<const uintptr_t*>(type);
            fn = aligned(info) ? *reinterpret_cast<const uintptr_t*>(info + ctx->toString) : 0;
        }
        if (inCode(fn)) {
            struct Str {
                uint64_t w0, w1, w2;
            };
            using ToString = Str (*)(const void* self, const void* data);
            const Str s = reinterpret_cast<ToString>(fn)(reinterpret_cast<const void*>(type), reinterpret_cast<const void*>(variant + 8));

            const uint8_t* sb = reinterpret_cast<const uint8_t*>(&s);
            const bool heap = (sb[23] & 0x80u) != 0;
            const uint8_t* ptr = heap ? reinterpret_cast<const uint8_t*>(s.w0) : sb;
            const uint64_t len = heap ? s.w1 : (uint64_t)sb[23];

            w.writeU8((uint8_t)structs::ValueTag::Native);
            w.writeU64(type);
            if (!heap || (validPtr(s.w0) && len <= (64ULL * 1024ULL * 1024ULL)))
                writeString(w, ptr, len);
            else
                writeString(w, sb, 0);

            if (heap && s.w0 != 0 && ctx->free != 0) {
                using Free = void (*)(void*);
                reinterpret_cast<Free>(ctx->free)(reinterpret_cast<void*>(s.w0));
            }
            return;
        }
    }

    unknown(w, type, payload);
}

cB static void record(structs::HookContext* ctx, uintptr_t remoteObj, uintptr_t arg1, uintptr_t arg2) {
    const auto role = static_cast<structs::HookRole>(ctx->role);
    structs::EventKind kind = structs::EventKind::FireServer;
    uint32_t flags = structs::flag::None;
    int32_t invokeId = 0;
    uintptr_t tuplePtr = 0;
    const uint8_t* single = nullptr;

    if (role == structs::HookRole::EventFire || role == structs::HookRole::UnreliableFire || role == structs::HookRole::FunctionInvoke) {
        if (role == structs::HookRole::EventFire)
            kind = structs::EventKind::FireServer;
        else if (role == structs::HookRole::UnreliableFire)
            kind = structs::EventKind::UnreliableFireServer;
        else
            kind = structs::EventKind::InvokeServer;

        if (aligned(arg1))
            tuplePtr = *reinterpret_cast<const uintptr_t*>(arg1);
    } else if (role == structs::HookRole::EventIn || role == structs::HookRole::UnreliableIn) {
        if (arg1 != ctx->desc)
            return;

        kind = (role == structs::HookRole::EventIn) ? structs::EventKind::OnClientEvent : structs::EventKind::UnreliableOnClientEvent;

        if (aligned(arg2)) {
            const uintptr_t vBegin = *reinterpret_cast<const uintptr_t*>(arg2);
            const uintptr_t vEnd = *reinterpret_cast<const uintptr_t*>(arg2 + 8);

            if (aligned(vBegin) && vEnd >= vBegin && (vEnd - vBegin) >= 80ULL) {
                const uintptr_t owner = *reinterpret_cast<const uintptr_t*>(vBegin + 8);

                if (owner != 0)
                    tuplePtr = *reinterpret_cast<const uintptr_t*>(vBegin + 16);
            }
        }
    } else if (role == structs::HookRole::FunctionIn) {
        bool isError = false;

        if (arg1 == ctx->desc)
            kind = structs::EventKind::OnClientInvoke;
        else if (ctx->returns && arg1 == ctx->success)
            kind = structs::EventKind::InvokeServerReturn;
        else if (ctx->returns && arg1 == ctx->error) {
            kind = structs::EventKind::InvokeServerError;
            isError = true;
        } else
            return;

        if (aligned(arg2)) {
            const uintptr_t vBegin = *reinterpret_cast<const uintptr_t*>(arg2);
            const uintptr_t vEnd = *reinterpret_cast<const uintptr_t*>(arg2 + 8);

            if (aligned(vBegin) && vEnd >= vBegin && (vEnd - vBegin) >= 160ULL) {
                invokeId = *reinterpret_cast<const int32_t*>(vBegin + 16);
                flags |= structs::flag::HasInvokeId;

                if (isError) {
                    single = reinterpret_cast<const uint8_t*>(vBegin + 80);
                } else {
                    const uintptr_t owner = *reinterpret_cast<const uintptr_t*>(vBegin + 88);

                    if (owner != 0)
                        tuplePtr = *reinterpret_cast<const uintptr_t*>(vBegin + 96);
                }
            }
        }
    } else {
        return;
    }

    auto* ring = reinterpret_cast<structs::RingHeader*>(ctx->ring);

    if (!aligned(ctx->ring))
        return;

    bool locked = false;

    for (uint32_t spin = 0; spin < 4096; ++spin) {
        uint64_t expected = 0;

        if (__atomic_compare_exchange_n(&ring->lock, &expected, 1ULL, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
            locked = true;
            break;
        }

__asm__ volatile("yield");
    }

    if (!locked) {
        __atomic_fetch_add(&ring->droppedBusy, 1ULL, __ATOMIC_RELAXED);
        return;
    }

    const uint64_t size = ring->capacity;
    const uint64_t writePos = ring->writePos;
    const uint64_t readPos = __atomic_load_n(&ring->readPos, __ATOMIC_ACQUIRE);
    const uint64_t used = writePos - readPos;
    const uint64_t free = (used < size) ? (size - used) : 0;

    if (free < sizeof(structs::EventRecordHeader) + 64) {
        __atomic_fetch_add(&ring->droppedFull, 1ULL, __ATOMIC_RELAXED);
        __atomic_store_n(&ring->lock, 0ULL, __ATOMIC_RELEASE);
        return;
    }

    const uint64_t limit = free < structs::MaxEventBytes ? free : structs::MaxEventBytes;
    Writer w{
        reinterpret_cast<uint8_t*>(ctx->ring + structs::RingHeaderBytes),
        size - 1ULL,
        writePos,
        writePos + sizeof(structs::EventRecordHeader),
        writePos + limit,
        false,
    };

    path(w, ctx, remoteObj);

    const uint8_t* clsPtr = nullptr;
    uint64_t clsLen = 0;

    if (className(ctx, remoteObj, clsPtr, clsLen)) {
        const uint16_t clamped = clsLen > 128 ? 128 : (uint16_t)clsLen;
        w.writeU16(clamped);

        if (clamped > 0)
            w.writeBytes(clsPtr, clamped);
    } else {
        w.writeU16(0);
    }

    uint32_t args = 0, savedArgs = 0;

    if (single != nullptr) {
        args = 1;
        savedArgs = 1;
        writeValue(w, ctx, single, 0);
    } else if (aligned(tuplePtr)) {
        const uintptr_t begin = *reinterpret_cast<const uintptr_t*>(tuplePtr);
        const uintptr_t end = *reinterpret_cast<const uintptr_t*>(tuplePtr + 8);

        if (end >= begin && ((end - begin) % 80ULL) == 0 && (end - begin) <= (4096ULL * 80ULL) && (begin == end || aligned(begin))) {
            args = (uint32_t)((end - begin) / 80ULL);
            savedArgs = args > structs::MaxArgs ? structs::MaxArgs : args;

            if (savedArgs < args)
                flags |= structs::flag::TupleTruncated;

            for (uint32_t i = 0; i < savedArgs && !w.full; ++i)
                writeValue(w, ctx, reinterpret_cast<const uint8_t*>(begin + (uintptr_t)i * 80ULL), 0);
        } else {
            flags |= structs::flag::TupleMissing;
        }
    } else {
        flags |= structs::flag::TupleMissing;
    }

    while (!w.full && ((w.pos - w.startPos) & 7ULL) != 0)
        w.writeU8(0);

    if (!w.full) {
        const uint64_t seq = ring->totalEvents + 1ULL;
        ring->totalEvents = seq;

        structs::EventRecordHeader hdr{};
        hdr.magic = structs::RecordMagic;
        hdr.recordBytes = (uint32_t)(w.pos - w.startPos);
        hdr.sequence = seq;
        hdr.kind = (uint32_t)kind;
        hdr.flags = flags;
        hdr.remotePtr = remoteObj;
        hdr.invokeId = invokeId;
        hdr.totalArgs = args;
        hdr.capturedArgs = savedArgs;
        hdr.reserved = 0;

        w.writeAt(w.startPos, &hdr, sizeof(hdr));
        __atomic_store_n(&ring->writePos, w.pos, __ATOMIC_RELEASE);
    } else {
        __atomic_fetch_add(&ring->droppedFull, 1ULL, __ATOMIC_RELAXED);
    }

    __atomic_store_n(&ring->lock, 0ULL, __ATOMIC_RELEASE);
}

Stub stub() {
    Stub pkg{};
    const auto startSize = sizeof(start);
    const auto bodySize = (size_t)(bodyEnd - bodyStart);
    const size_t bodyBase = (startSize + 15u) & ~size_t{15u};
    const size_t total = bodyBase + bodySize;

    if (startSize == 0 || bodySize == 0 || total > memory::hooks::page)
        return pkg;

    pkg.code.assign(total, 0);
    for (size_t i = 0; i < startSize; ++i)
        pkg.code[i] = start[i];
    for (size_t i = 0; i < bodySize; ++i)
        pkg.code[bodyBase + i] = bodyStart[i];

    const auto recordAddr = (uintptr_t)&record;
    const auto bodyStartAddr = (uintptr_t)bodyStart;
    pkg.offset = bodyBase + (recordAddr - bodyStartAddr);
    return pkg;
}

structs::ResolvedTypes types(uintptr_t base) {
    namespace t = Offsets::RemoteTypes;
    structs::ResolvedTypes r{};
    r.typeNull = base + t::Null;
    r.typeInstance = base + t::Instance;
    r.typeObject = base + t::Object;
    r.typeBool = base + t::Bool;
    r.typeFloat = base + t::Float;
    r.typeInt32 = base + t::Int32;
    r.typeInt64 = base + t::Int64;
    r.typeDouble = base + t::Double;
    r.typeString = base + t::String;
    r.typeArray = base + t::Array;
    r.typeDictionary = base + t::Dictionary;
    r.typeBuffer = base + t::Buffer;
    r.typeBinaryString = base + t::BinaryString;
    r.typeContentId = base + t::ContentId;
    return r;
}

}

#endif
