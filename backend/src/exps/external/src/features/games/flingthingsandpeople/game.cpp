#include "dm.hpp"

namespace games::flingthingsandpeople {

static constexpr uint64_t gameId = 2668101271;

bool active() {
    auto client = api::current();
    if (!client)
        return false;

    return datamodel::gameId(client->game.load()) == gameId;
}

bool silent() {
    return active() && config::current().aimbot.mode == "SilentGrab";
}

}
