#include "dm.hpp"
#include <array>
#include <cmath>
#include <algorithm>

namespace basepart {

static bool near(float a, float b, float tolerance = 0.002f) {
    return std::isfinite(a) && std::abs(a - b) <= tolerance;
}

static std::vector<uptr> vectors(uptr object, std::array<float, 3> value) {
    std::vector<uptr> out;

    for (uptr off = 0; off + sizeof(value) <= 0x800; off += 4) {
        std::array<float, 3> got;
        if (!memory::read(object + off, got.data(), sizeof(got)))
            continue;
        if (near(got[0], value[0]) && near(got[1], value[1]) && near(got[2], value[2]))
            out.push_back(off);
    }

    return out;
}

static Primitive primitive(uptr pos, uptr size) {
    std::vector<Primitive> found;
    memory::cache(true);

    for (uptr off = 0x80; off < 0x400; off += 8) {
        auto a = memory::read<uptr>(pos + off);
        auto b = memory::read<uptr>(size + off);

        if (!memory::valid(a) || !memory::valid(b) || a == b)
            continue;

        auto positions = vectors(a, {255.0f, 84.7f, -255.0f});
        if (positions.empty())
            continue;

        auto sizes = vectors(b, {77.1f, 4.2f, 99.0f});
        for (auto p : positions) {
            for (auto s : sizes)
                found.push_back({off, p, s});
        }
    }

    memory::cache(false);

    if (found.size() > 1) {
        auto first = found.front();
        auto live = first;
        bool same = true;

        for (auto value : found) {
            if (value.field != first.field || value.size != first.size)
                same = false;
            if (value.pos < live.pos)
                live = value;
        }

        if (same)
            found = {live};
    }

    if (found.size() != 1)
        dump::couldntFind();
    return found.front();
}

static uptr flags(const std::array<uptr, 6>& parts, uptr end, uint8_t& anchored, uint8_t& collide) {
    std::vector<Flags> found;

    auto start = end > 16 ? end - 16 : 0;
    for (uptr off = start; off < end; off++) {
        std::array<uint8_t, 6> values{};
        bool valid = true;
        for (size_t i = 0; i < parts.size(); i++) {
            if (!memory::read(parts[i] + off, &values[i], sizeof(values[i]))) {
                valid = false;
                break;
            }
        }
        if (!valid)
            continue;

        for (unsigned a = 1; a < 256; a <<= 1) {
            if (!(values[0] & a) || !(values[1] & a) || !(values[2] & a) || (values[3] & a) || (values[4] & a) || !(values[5] & a))
                continue;

            for (unsigned c = 1; c < 256; c <<= 1) {
                if ((values[0] & c) && !(values[1] & c) && (values[2] & c) && (values[3] & c) && (values[4] & c) && (values[5] & c)) {
                    found.push_back({off, static_cast<uint8_t>(a), static_cast<uint8_t>(c)});
                }
            }
        }
    }

    if (found.size() != 1)
        dump::couldntFind();

    anchored = found[0].anchored;
    collide = found[0].collide;
    return found[0].offset;
}

static uptr rotation(uptr prim, uptr position) {
    std::vector<uptr> found;

    for (uptr off = 0; off + 36 <= 0x800; off += 4) {
        if (off + 36 != position)
            continue;

        float m[9];
        if (!memory::read(prim + off, m, sizeof(m)))
            continue;

        bool valid = true;
        for (int row = 0; row < 3; row++) {
            float norm = 0;
            for (int col = 0; col < 3; col++)
                norm += m[row * 3 + col] * m[row * 3 + col];
            valid &= near(norm, 1, 0.001f);
        }
        if (!valid)
            continue;

        constexpr float degrees = 57.295779513f;
        float x = std::atan2(-m[7], m[8]) * degrees;
        float y = std::asin(std::clamp(m[6], -1.0f, 1.0f)) * degrees;
        float z = std::atan2(-m[3], m[0]) * degrees;
        if (near(x, -78.81f, 0.1f) && near(y, 16.93f, 0.1f) && near(z, 21.32f, 0.1f))
            found.push_back(off);
    }

    return dump::one(found);
}

static uptr velocity(uptr prim, uptr position) {
    std::vector<uptr> found;

    for (auto off : vectors(prim, {100.0f, 59.2f, 2.0f})) {
        if (off == position + 12)
            found.push_back(off);
    }

    return dump::one(found);
}

static uptr angularVelocity(uptr prim, uptr velocity) {
    std::vector<uptr> found;

    for (auto off : vectors(prim, {67.0f, 67.69f, 6.0f})) {
        if (off == velocity + 12)
            found.push_back(off);
    }

    return dump::one(found);
}

static uptr transparency(uptr transparent, uptr pos) {
    float a = 0.231f;
    float b = 0.749f;
    std::vector<uptr> found;

    for (auto off : dump::matches(transparent, &a, sizeof(a), 0x800)) {
        if (near(memory::read<float>(pos + off), b))
            found.push_back(off);
    }

    return dump::one(found);
}

static uptr localTransparency(uptr transparent, uptr pos, uptr trans) {
    uptr found = 0;

    for (auto off : arch::fields("LocalTransparencyModifier", "BasePart")) {
        if (off >= trans)
            continue;

        float first = memory::read<float>(transparent + off);
        float second = memory::read<float>(pos + off);
        bool valid = std::isfinite(first) && std::isfinite(second);
        valid &= first >= 0 && first <= 1;
        valid &= second >= 0 && second <= 1;
        if (valid && off > found)
            found = off;
    }

    if (!found)
        dump::couldntFind();
    return found;
}

static uptr color(uptr part) {
    std::vector<uptr> found;
    for (auto off : arch::fields("Color", "BasePart", part)) {
        uint8_t value = 0;
        if (memory::read(part + off, &value, sizeof(value)) && value == 121)
            found.push_back(off);
    }
    return dump::one(found);
}

void scan() {
    auto workspace = services::WorkspaceService();
    auto pos = instance::findFirstChild(workspace, "Position");
    auto size = instance::findFirstChild(workspace, "Size");
    auto rotated = instance::findFirstChild(workspace, "Rotation");
    auto moving = instance::findFirstChild(workspace, "Velocity");
    auto transparent = instance::findFirstChild(workspace, "67");
    auto unanchored = instance::findFirstChild(workspace, "Anchored");

    auto result = primitive(pos, size);
    auto posPrim = memory::read<uptr>(pos + result.field);
    auto sizePrim = memory::read<uptr>(size + result.field);
    auto rotationPrim = memory::read<uptr>(rotated + result.field);
    auto velocityPrim = memory::read<uptr>(moving + result.field);
    auto transparentPrim = memory::read<uptr>(transparent + result.field);
    auto unanchoredPrim = memory::read<uptr>(unanchored + result.field);

    uint8_t anchored = 0;
    uint8_t collide = 0;
    auto flag = flags({posPrim, sizePrim, rotationPrim, transparentPrim, unanchoredPrim, velocityPrim}, result.size, anchored, collide);
    auto rotate = rotation(rotationPrim, result.pos);
    auto linearVelocity = velocity(velocityPrim, result.pos);
    auto trans = transparency(transparent, pos);
    auto rgb = color(pos);

    dump::add("BasePart::Primitive", result.field);
    dump::add("BasePart::Color", rgb);
    dump::add("BasePart::ReadableTransparency", trans);
    dump::add("BasePart::LocalTransparencyModifier", localTransparency(transparent, pos, trans));
    dump::add("Primitive::Position", result.pos);
    dump::add("Primitive::Size", result.size);
    dump::add("Primitive::Rotation", rotate);
    dump::add("Primitive::CFrame", rotate);
    dump::add("Primitive::AssemblyLinearVelocity", linearVelocity);
    dump::add("Primitive::AssemblyAngularVelocity", angularVelocity(velocityPrim, linearVelocity));
    dump::add("Primitive::Flags", flag);
    dump::add("PrimitiveFlags::Anchored", anchored);
    dump::add("PrimitiveFlags::CanCollide", collide);
}

}
