#include "dm.hpp"
#include <chrono>
#include <cmath>
#include <thread>

namespace infjump {

static float velocity(const localplayer::Data& local) {
    if (usejumppower::get(local.humanoid))
        return jumppower::get(local.humanoid);

    auto height = jumpheight::get(local.humanoid);
    return std::sqrt(2 * gravity::get() * height);
}

static bool jump(const localplayer::Data& local, float speed) {
    auto velocity = memory::read<visual::Vec3>(local.primitive + Offsets::Primitive::AssemblyLinearVelocity);
    if (velocity.y < speed)
        velocity.y = speed;

    return memory::write(local.primitive + Offsets::Primitive::AssemblyLinearVelocity, velocity);
}

int run(bool) {
    localplayer::Data local{};
    auto end = std::chrono::steady_clock::time_point{};
    float speed = 0;
    uint64_t epoch = 0;

    while (true) {
        if (epoch != api::current()->epoch) {
            local = {};
            end = {};
            epoch = api::current()->epoch;
        }
        if (!api::ready() || !features::on(features::Name::Infjump)) {
            end = {};
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        bool focused = input::focused();
        auto now = std::chrono::steady_clock::now();

        if (!focused) {
            end = {};
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        if (input::pressed(49)) { // space

            local = localplayer::get();
            if (!memory::valid(local.humanoid) || !memory::valid(local.primitive))
                continue;

            speed = velocity(local);
            end = std::chrono::steady_clock::now() + std::chrono::milliseconds(34);
        }

        if (now < end)
            jump(local, speed);
    }
}

}
