#include "dm.hpp"

namespace clicktp {

bool set() {
    auto player = localplayer::get();

    if (!memory::valid(player.humanoid) || !memory::valid(player.primitive))
        return false;

    if (!localplayer::teleport(player, 3))
        return false;

    api::current()->moved = true;
    bool ok = memory::write(player.primitive + Offsets::Primitive::AssemblyLinearVelocity, visual::Vec3{});
    ok &= memory::write(player.primitive + Offsets::Primitive::AssemblyAngularVelocity, visual::Vec3{});

    return ok;
}

void run() {
    auto* client = api::current();
    const auto& settings = config::current().clicktp;
    bool down = input::button(settings.trigger);
    bool pressed = down && !client->click;
    client->click = down;

    if (!pressed || !settings.enabled || config::current().freecam.enabled || !input::focused())
        return;

    set();
}

}
