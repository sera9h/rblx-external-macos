#include "dm.hpp"
#include <chrono>
#include <thread>

namespace velocityspeed {

bool set(float x, float z, float speed) {
    auto localplayer = localplayer::get();
    if (!memory::valid(localplayer.primitive) || !memory::valid(localplayer.cam))
        return false;

    float frame[12];
    visual::Vec3 velocity{};
    if (!memory::read(localplayer.cam + Offsets::Camera::CFrame, frame, sizeof(frame)))
        return false;
    if (!memory::read(localplayer.primitive + Offsets::Primitive::AssemblyLinearVelocity, &velocity, sizeof(velocity)))
        return false;

    visual::Vec3 direction{
        frame[0] * x - frame[2] * z,
        0,
        frame[6] * x - frame[8] * z
    };

    if (visual::unit(direction)) {
        velocity.x = direction.x * speed;
        velocity.z = direction.z * speed;
    } else {
        velocity.x = 0;
        velocity.z = 0;
    }

    return memory::write(localplayer.primitive + Offsets::Primitive::AssemblyLinearVelocity, velocity);
}

int run(bool) {
    while (true) {
        if (!api::ready() || !config::current().velocityspeed.enabled || features::on(features::Name::Freecam)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        bool focused = input::focused();
        const auto& settings = config::current();

        float x = focused && input::key(settings.fly.right);
        x -= focused && input::key(settings.fly.left);
        float z = focused && input::key(settings.fly.forward);
        z -= focused && input::key(settings.fly.back);
        set(x, z, settings.velocityspeed.speed);
    }
}

}
