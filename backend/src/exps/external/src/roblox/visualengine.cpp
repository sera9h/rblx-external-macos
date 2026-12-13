#include <cmath>
#include "dm.hpp"

// skidded <3

namespace visual {

bool unit(Vec3& v) {
    float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (!std::isfinite(len) || len < 0.0001f)
        return false;

    v.x /= len;
    v.y /= len;
    v.z /= len;
    return true;
}

bool state(uptr base, State& out) {
    auto engine = memory::read<uptr>(base + Offsets::VisualEngine::Pointer);
    if (!memory::valid(engine))
        return false;

    Vec2 dimensions{};
    if (!memory::read(engine + Offsets::VisualEngine::Dimensions, &dimensions, sizeof(dimensions)))
        return false;
    if (!memory::read(engine + Offsets::VisualEngine::ViewMatrix, out.matrix, sizeof(out.matrix)))
        return false;

    float values[] = {
        dimensions.x,
        dimensions.y
    };
    for (float value : values) {
        if (!std::isfinite(value) || value < 1 || value > 16384)
            return false;
    }

    out.width = dimensions.x;
    out.height = dimensions.y;
    return true;
}

bool project(const State& state, const Vec3& world, Vec2& out) {
    const float* m = state.matrix;
    float x = world.x * m[0] + world.y * m[1] + world.z * m[2] + m[3];
    float y = world.x * m[4] + world.y * m[5] + world.z * m[6] + m[7];
    float w = world.x * m[12] + world.y * m[13] + world.z * m[14] + m[15];

    if (!std::isfinite(w) || w < 0.1f)
        return false;

    out.x = (1 + x / w) * state.width * 0.5f;
    out.y = (1 - y / w) * state.height * 0.5f;
    return std::isfinite(out.x) && std::isfinite(out.y);
}

}
