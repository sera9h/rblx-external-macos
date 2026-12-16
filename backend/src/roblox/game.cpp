#include "dm.hpp"

namespace gov {

uptr game(uptr base) {
    // fake dm to real dm method
    // the other methods that I used for fdm2rdm in the past on mac were shitty

    auto fake = memory::read<uptr>(base + Offsets::FakeDataModel::Pointer);
    if (!memory::valid(fake))
        return 0;

    auto game = memory::read<uptr>(fake + Offsets::FakeDataModel::RealDataModel);
    return memory::valid(game) ? game : 0;
}

std::vector<uptr> players() {
    std::vector<uptr> out;
    auto service = services::PlayerService();
    if (!memory::valid(service))
        return out;

    for (auto player : instance::children(service)) {
        if (instance::className(player) == "Player")
            out.push_back(player);
    }

    return out;
}

uptr character(uptr player) {
    if (!memory::valid(player))
        return 0;

    return memory::read<uptr>(player + Offsets::Player::ModelInstance);
}

uptr humanoid(uptr character) {
    if (!memory::valid(character))
        return 0;

    return instance::findFirstChildOfClass(character, "Humanoid");
}

}
