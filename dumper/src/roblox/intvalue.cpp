#include "dm.hpp"

namespace intvalue {

void scan() {
    auto workspace = services::WorkspaceService();
    auto holder = instance::findFirstChild(workspace, "AnimationTrackHolder");
    if (instance::className(holder) != "ObjectValue")
        dump::couldntFind();

    std::vector<uintptr_t> found;
    for (auto off : arch::fields("Value", "IntValue")) {
        auto value = memory::read<uintptr_t>(holder + off);
        if (instance::className(value) == "AnimationTrack")
            found.push_back(off);
    }

    dump::add("IntValue::Value", dump::one(found));
}

}
