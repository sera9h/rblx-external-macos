#include <cmath>
#include "dm.hpp"

namespace camera {

// camera aiming
bool aim(uptr cam, const visual::Vec3& point, float alpha) {
    if (!memory::valid(cam))
        return false;

    float frame[12];
    if (!memory::read(cam + Offsets::Camera::CFrame, frame, sizeof(frame)))
        return false;
    for (float value : frame) {
        if (!std::isfinite(value))
            return false;
    }

    visual::Vec3 back{frame[9] - point.x, frame[10] - point.y, frame[11] - point.z};
    if (!visual::unit(back))
        return false;

    // never aim (almost) straight up or down: the camera flips around there
    constexpr float maxPitch = 0.985f;
    if (back.y > maxPitch || back.y < -maxPitch) {
        float flat = std::sqrt(back.x * back.x + back.z * back.z);
        if (flat < 0.0001f)
            return false;
        float y = back.y > 0 ? maxPitch : -maxPitch;
        float scale = std::sqrt(1.0f - y * y) / flat;
        back = {back.x * scale, y, back.z * scale};
    }

    // smoothing: only turn part of the way from the current look direction this step
    if (alpha < 1.0f) {
        visual::Vec3 current{frame[2], frame[5], frame[8]};
        // skip torn reads
        float length = current.x * current.x + current.y * current.y + current.z * current.z;
        if (!(length > 0.9f && length < 1.1f))
            return false;
        visual::Vec3 blended{
            current.x + (back.x - current.x) * alpha,
            current.y + (back.y - current.y) * alpha,
            current.z + (back.z - current.z) * alpha
        };
        if (visual::unit(blended))
            back = blended;
    }

    visual::Vec3 right{back.z, 0, -back.x};
    if (!visual::unit(right))
        return false;

    visual::Vec3 up{
        back.y * right.z - back.z * right.y,
        back.z * right.x - back.x * right.z,
        back.x * right.y - back.y * right.x
    };

    float rotation[] = {
        right.x, up.x, back.x,
        right.y, up.y, back.y,
        right.z, up.z, back.z
    };
    return memory::write(cam + Offsets::Camera::CFrame, rotation, sizeof(rotation));
}

}

// i'll write camera aimming later