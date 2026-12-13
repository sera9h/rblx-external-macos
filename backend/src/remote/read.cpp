#include "remote.hpp"

#include <utility>
#include <cstring>

namespace remote::decode {

namespace {

class Reader {
public:
    Reader(const uint8_t* data, size_t size) : data_(data), size_(size) {}

    bool readBytes(void* dst, size_t n) {
        if (pos_ > size_ || n > size_ - pos_)
            return false;

        if (n > 0) {
            std::memcpy(dst, data_ + pos_, n);
            pos_ += n;
        }

        return true;
    }

    template <typename T>
    bool read(T& out) {
        return readBytes(&out, sizeof(T));
    }

    bool string(std::string& out, size_t n) {
        if (pos_ > size_ || n > size_ - pos_)
            return false;

        out.assign(reinterpret_cast<const char*>(data_ + pos_), n);
        pos_ += n;
        return true;
    }

private:
    const uint8_t* data_;
    size_t size_;
    size_t pos_ = 0;
};

bool path(Reader& c, bool& valid, std::vector<std::string>& segs) {
    uint8_t state = 0;
    uint8_t count = 0;
    if (!c.read(state) || !c.read(count) || state > 1 || count > structs::MaxPathDepth || (state == 0 && count != 0))
        return false;

    valid = state != 0;
    segs.clear();
    segs.reserve(count);

    for (uint8_t i = 0; i < count; ++i) {
        uint16_t len = 0;
        if (!c.read(len) || len > 256)
            return false;

        std::string seg;
        if (!c.string(seg, len))
            return false;

        segs.push_back(std::move(seg));
    }

    return true;
}

bool value(Reader& c, Value& v, uint32_t depth) {
    if (depth > structs::MaxDepth)
        return false;

    uint8_t tag = 0;
    if (!c.read(tag))
        return false;

    v.tag = static_cast<structs::ValueTag>(tag);

    switch (v.tag) {
    case structs::ValueTag::Nil:
    case structs::ValueTag::Truncated:
        return true;

    case structs::ValueTag::Bool: {
        uint8_t b = 0;
        if (!c.read(b))
            return false;
        v.flag = b;
        v.boolean = (b != 0);
        return true;
    }

    case structs::ValueTag::Int32:
        return c.read(v.i32);
    case structs::ValueTag::Int64:
        return c.read(v.i64);
    case structs::ValueTag::Float:
        return c.read(v.f32);
    case structs::ValueTag::Double:
        return c.read(v.f64);

    case structs::ValueTag::String:
    case structs::ValueTag::Buffer: {
        uint32_t cap = 0;
        if (!c.read(v.length) || !c.read(cap))
            return false;
        return c.string(v.bytes, cap);
    }

    case structs::ValueTag::Instance:
        return c.read(v.object) && path(c, v.pathValid, v.path);

    case structs::ValueTag::ObjectRef:
        return c.read(v.object);

    case structs::ValueTag::Array: {
        uint32_t cap = 0;
        if (!c.read(v.items) || !c.read(cap) || cap > structs::MaxItems)
            return false;
        v.array.resize(cap);
        for (uint32_t i = 0; i < cap; ++i)
            if (!value(c, v.array[i], depth + 1))
                return false;
        return true;
    }

    case structs::ValueTag::Dictionary: {
        uint32_t cap = 0;
        if (!c.read(v.items) || !c.read(cap) || cap > structs::MaxItems)
            return false;

        v.dict.resize(cap);
        for (uint32_t i = 0; i < cap; ++i) {
            auto& e = v.dict[i];
            uint32_t nameSize = 0;
            if (!c.read(e.nameSize) || !c.read(nameSize))
                return false;

            if (e.nameSize == 0xFFFFFFFFU) {
                e.valid = false;
            } else {
                e.valid = (e.nameSize == nameSize);
                if (!c.string(e.name, nameSize))
                    return false;
            }
            e.value = std::make_shared<Value>();
            if (!value(c, *e.value, depth + 1))
                return false;
        }

        return true;
    }

    case structs::ValueTag::Unknown:
        return c.read(v.type) && c.readBytes(v.raw.data(), v.raw.size());

    case structs::ValueTag::Native: {
        uint32_t cap = 0;
        if (!c.read(v.type) || !c.read(v.length) || !c.read(cap))
            return false;
        return c.string(v.bytes, cap);
    }
    }

    return false;
}

}

bool parse(const uint8_t* data, size_t size, Event& out) {
    out = Event{};
    if (!data || size < sizeof(structs::EventRecordHeader))
        return false;

    Reader c(data, size);
    if (!c.read(out.header))
        return false;

    if (out.header.magic != structs::RecordMagic)
        return false;

    if (out.header.recordBytes < sizeof(structs::EventRecordHeader) || out.header.recordBytes > size)
        return false;

    if (out.header.capturedArgs > structs::MaxArgs)
        return false;

    if (!path(c, out.pathValid, out.path)) {
        out.error = true;
        return true;
    }

    uint16_t clsLen = 0;
    if (!c.read(clsLen) || !c.string(out.className, clsLen)) {
        out.error = true;
        return true;
    }

    out.args.reserve(out.header.capturedArgs);
    for (uint32_t i = 0; i < out.header.capturedArgs; ++i) {
        Value v;
        if (!value(c, v, 0)) {
            out.error = true;
            break;
        }

        out.args.push_back(std::move(v));
    }

    return true;
}

}
