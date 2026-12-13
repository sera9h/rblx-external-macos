#include "dm.hpp"
#include <thread>
#include <array>

namespace features {

void start() {
    auto client = api::current();

    client->fly = std::thread([client] {
        api::bind(client);
        fly::run(true);
    });

    client->freecam = std::thread([client] {
        api::bind(client);
        freecam::run(true);
    });

    client->aim = std::thread([client] {
        api::bind(client);
        aimbot::run(true);
    });

    for (auto run : {
        infjump::run,
        noclip::run,
        triggerbot::run,
        wallcheck::run,
        velocityspeed::run,
        chams::run,
        desync::run
    }) {
        std::thread([client, run] {
            api::bind(client);
            run(true);
        }).detach();
    }

    std::thread([client] {
        api::bind(client);
        hitboxexpander::run(true);
    }).detach();
}

void update() {
    humanoid::run(true);
    workspace::run(true);
    fullbright::run();
    fov::run();
    nofog::run();
    unlockedcamerazoom::run();
    spectate::run();
}

bool on(Name name) {
    const auto& settings = config::current();
    const std::array values{
        settings.esp.enabled,
        settings.aimbot.enabled,
        settings.triggerbot.enabled,
        settings.fly.enabled,
        settings.freecam.enabled,
        settings.infjump.enabled,
        settings.noclip.enabled
    };
    bool enabled = values[static_cast<size_t>(name)];

    if (name == Name::Freecam || name == Name::Esp || name == Name::Noclip)
        return enabled;
    if (name == Name::Fly && settings.velocityspeed.enabled)
        return false;
    return enabled && !settings.freecam.enabled;
}

}
