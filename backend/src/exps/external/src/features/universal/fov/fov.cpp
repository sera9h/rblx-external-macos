#include "dm.hpp"

namespace fov {

void run() {
    auto camera = localplayer::camera();
    if (!memory::valid(camera))
        return;

    const float radians = config::current().number("fov", "value") * 3.14159265358979f / 180.0f;
    api::store().setValue("fov", camera, Offsets::Camera::FieldOfView, radians);
}

}
