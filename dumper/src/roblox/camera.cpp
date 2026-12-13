#include "dm.hpp"
#include <array>
#include <cmath>

namespace camera {

static bool valid(const float* value) {
    for (int i = 0; i < 12; ++i) {
        if (!std::isfinite(value[i]))
            return false;
    }

    constexpr float tolerance = 0.01f;
    for (int a = 0; a < 3; ++a) {
        for (int b = a; b < 3; ++b) {
            float dot = 0;
            for (int k = 0; k < 3; ++k)
                dot += value[a * 3 + k] * value[b * 3 + k];
            if (std::abs(dot - (a == b ? 1.0f : 0.0f)) > tolerance)
                return false;
        }
    }

    float x = value[4] * value[8] - value[5] * value[7];
    float y = value[3] * value[8] - value[5] * value[6];
    float z = value[3] * value[7] - value[4] * value[6];
    float det = value[0] * x - value[1] * y + value[2] * z;
    return std::abs(det - 1.0f) <= tolerance;
}

static uptr current() {
    auto workspace = services::WorkspaceService();
    auto camera = memory::read<uptr>(workspace + dump::get("Workspace::CurrentCamera"));
    if (instance::className(camera) != "Camera")
        dump::couldntFind();
    return camera;
}

static uptr viewport(uptr cam) {
    std::vector<uptr> found;

    for (uptr off = 0; off < 0x400; off += 4) {
        float inset = memory::read<float>(cam + off);
        if (!std::isfinite(inset) || inset < 20 || inset > 100)
            continue;

        float content = visualengine::height() - inset;
        for (auto at : dump::matches(cam, &content, sizeof(content), 0x400)) {
            if (at >= 8)
                found.push_back(at - 8);
        }
    }

    return dump::one(found);
}

static uptr cframe(uptr cam) {
    std::vector<uptr> found;
    for (auto off : arch::fields("CFrame", "Camera")) {
        std::array<float, 12> value{};
        if (memory::read(cam + off, value.data(), sizeof(value)) && valid(value.data()))
            found.push_back(off);
    }
    return dump::one(found);
}

void scan() {
    auto cam = current();
    std::array<float, 2> size = {visualengine::width(), visualengine::height()};

    dump::add("Camera::CFrame", cframe(cam));
    dump::add("Camera::CameraSubject", dump::property("CameraSubject", "Camera"));
    dump::add("Camera::CameraType", dump::property("CameraType", "Camera"));
    dump::add("Camera::FieldOfView", dump::property("FieldOfView", "Camera"));
    dump::add("Camera::ViewportSize", dump::one(dump::matches(cam, size.data(), sizeof(size), 0x400)));
    dump::add("Camera::Viewport", viewport(cam));
}

}
