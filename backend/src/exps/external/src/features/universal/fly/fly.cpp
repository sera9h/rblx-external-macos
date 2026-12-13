#include "dm.hpp"
#include <cmath>
#include <algorithm>

// credits to @doggowarrior14252672 on Discord for the POC and suggestion <3

namespace fly {

static thread_local Saved saved;

void reset() {
    auto* client = api::current();
    if (saved.primitive && saved.epoch == client->epoch && gov::game(memory::base()) == client->game) {
        bool ok = true;
        auto player = localplayer::get();
        if (player.primitive == saved.primitive) {
            ok &= memory::write(saved.primitive + Offsets::Primitive::AssemblyLinearVelocity, visual::Vec3{});
            ok &= memory::write(saved.primitive + Offsets::Primitive::AssemblyAngularVelocity, visual::Vec3{});
        }

        auto workspace = services::WorkspaceService();
        uptr world = 0;
        if (!memory::valid(workspace) || !memory::read(workspace + Offsets::Workspace::World, &world, sizeof(world)))
            ok = false;
        else if (world == saved.world)
            ok &= memory::write(world + Offsets::World::Gravity, saved.gravity);

        if (player.humanoid == saved.humanoid) {
            ok &= memory::write(saved.humanoid + Offsets::Humanoid::AutoRotate, saved.rotate);
            ok &= memory::write(saved.humanoid + Offsets::Humanoid::PlatformStand, saved.platform);
        }

        if (!ok)
            return;
    }

    saved = {};
    client->flying = false;
}

static bool save(const localplayer::Data& player, float height) {
    Saved data;
    data.humanoid = player.humanoid;
    data.primitive = player.primitive;
    data.world = memory::read<uptr>(services::WorkspaceService() + Offsets::Workspace::World);
    data.epoch = api::current()->epoch;
    data.y = height;

    if (!memory::valid(data.world) ||
        !memory::read(data.world + Offsets::World::Gravity, &data.gravity, sizeof(data.gravity)) ||
        !memory::read(player.humanoid + Offsets::Humanoid::PlatformStand, &data.platform, sizeof(data.platform)) ||
        !memory::read(player.humanoid + Offsets::Humanoid::AutoRotate, &data.rotate, sizeof(data.rotate)) ||
        !std::isfinite(data.gravity))
        return false;

    if (data.epoch != api::current()->epoch || gov::game(memory::base()) != api::current()->game)
        return false;

    saved = data;
    api::current()->flying = true;
    return true;
}

bool update() {
    const auto& settings = config::current().fly;
    float speed = settings.speed;
    if (!std::isfinite(speed) || speed < 0)
        return false;

    auto localplayer = localplayer::get();
    if (!memory::valid(localplayer.humanoid) ||
        !memory::valid(localplayer.primitive) ||
        !memory::valid(localplayer.cam))
        return false;

    float height = 0;
    if (!memory::read(localplayer.primitive + Offsets::Primitive::Position + sizeof(float), &height, sizeof(height)) ||
        !std::isfinite(height))
        return false;

    float frame[12];
    if (!memory::read(localplayer.cam + Offsets::Camera::CFrame, frame, sizeof(frame)))
        return false;

    for (float value : frame) {
        if (!std::isfinite(value))
            return false;
    }

    auto epoch = api::current()->epoch.load();
    if (saved.primitive != localplayer.primitive || saved.humanoid != localplayer.humanoid || saved.epoch != epoch) {
        reset();
        if (api::current()->flying)
            return false;
        if (!save(localplayer, height))
            return false;
    }

    bool focused = input::flyFocused();
    bool keys[] = {
        focused && input::key(settings.forward),
        focused && input::key(settings.left),
        focused && input::key(settings.back),
        focused && input::key(settings.right),
        focused && input::key(settings.up),
        focused && input::key(settings.down)
    };

    float x = keys[3] - keys[1];
    float y = keys[4] - keys[5];
    float z = keys[0] - keys[2];

    visual::Vec3 velocity{
        frame[0] * x - frame[2] * z,
        frame[3] * x + y - frame[5] * z,
        frame[6] * x - frame[8] * z
    };

    if (!std::isfinite(velocity.x) || !std::isfinite(velocity.y) || !std::isfinite(velocity.z))
        return false;

    if (visual::unit(velocity)) {
        velocity.x *= speed;
        velocity.y *= speed;
        velocity.z *= speed;
    }

    if (api::current()->moved.exchange(false)) {
        saved.y = height;
        saved.lift = false;
    }

    bool moving = std::abs(velocity.y) > 0.0001f;
    if (moving || saved.moving) {
        saved.y = height;
        saved.moving = moving;
        saved.lift = false;
    }

    // this stops velocity from slowly floating down which pmtfo
    if (!saved.moving) {
        float distance = saved.y - height;
        if (distance > 1.0f)
            saved.lift = true;
        if (distance <= 0)
            saved.lift = false;

        if (saved.lift)
            velocity.y += std::min(distance * 8.0f, speed);
    }

    return memory::write(saved.world + Offsets::World::Gravity, 0.0f) &&
        memory::write(saved.humanoid + Offsets::Humanoid::PlatformStand, true) &&
        memory::write(saved.humanoid + Offsets::Humanoid::AutoRotate, false) &&
        memory::write(saved.primitive + Offsets::Primitive::Rotation, frame, 9 * sizeof(float)) &&
        memory::write(saved.primitive + Offsets::Primitive::AssemblyAngularVelocity, visual::Vec3{}) &&
        memory::write(saved.primitive + Offsets::Primitive::AssemblyLinearVelocity, velocity);
}

}
