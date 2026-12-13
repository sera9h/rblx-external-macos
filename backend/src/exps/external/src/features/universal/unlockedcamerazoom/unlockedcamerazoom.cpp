#include "dm.hpp"

namespace unlockedcamerazoom {

void run() {
    auto player = localplayer::get().player;
    if (!memory::valid(player))
        return;

    auto& saved = api::store();
    saved.setValue("unlockedcamerazoomMin", player, Offsets::Player::MinZoomDistance, 0.0f, "unlockedcamerazoom");
    saved.setValue("unlockedcamerazoomMax", player, Offsets::Player::MaxZoomDistance, 1000000000000000.0f, "unlockedcamerazoom");
}

}
