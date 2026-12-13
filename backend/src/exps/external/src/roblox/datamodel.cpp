#include "dm.hpp"

namespace datamodel {

uint64_t gameId(uptr game) {
    auto offset = static_cast<uintptr_t>(Offsets::DataModel::InstanceOffset);
    if (!memory::valid(game) || game < offset || gov::game(memory::base()) != game)
        return 0;

    uint64_t id = 0;
    if (!memory::read(game - offset + Offsets::DataModel::GameId, &id, sizeof(id)))
        return 0;

    return id;
}

uint64_t placeId(uptr game) {
    auto offset = static_cast<uintptr_t>(Offsets::DataModel::InstanceOffset);
    if (!memory::valid(game) || game < offset || gov::game(memory::base()) != game)
        return 0;

    uint64_t id = 0;
    if (!memory::read(game - offset + Offsets::DataModel::PlaceId, &id, sizeof(id)))
        return 0;

    return id;
}

}
