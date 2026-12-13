#include "dm.hpp"

namespace userinputservice {

void scan() {
    auto players = services::PlayerService();
    auto player = memory::read<uptr>(players + dump::get("Player::LocalPlayer"));
    auto box = instance::walk(player, "PlayerGui.Enabled.TextBox");
    auto input = instance::walk("game.UserInputService");
    if (instance::className(box) != "TextBox")
        dump::couldntFind();

    uptr stateOffset = 0;
    uptr boxOffset = 0;
    bool found = false;

    for (uptr off = 0x200; off < 0x400 && !found; ++off) {
        auto state = memory::read<uptr>(input + off);
        if (!memory::valid(state))
            continue;

        for (uptr at = 0x20; at < 0x50; ++at) {
            if (memory::read<uptr>(state + at) != box)
                continue;

            stateOffset = off;
            boxOffset = at;
            found = true;
            break;
        }
    }

    if (!found)
        dump::couldntFind();

    dump::add("UserInputService::WindowInputState", stateOffset);
    dump::add("WindowInputState::CurrentTextBox", boxOffset);
}

}
