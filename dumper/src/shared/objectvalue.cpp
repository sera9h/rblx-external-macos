#include "dm.hpp"

namespace objectvalue {

void scan() {
    auto valueOffset = dump::get("IntValue::Value");

    auto workspace = instance::findFirstChild(dump::game, "Workspace");
    auto holder = workspace ? instance::findFirstChild(workspace, "AnimationTrackHolder") : 0;
    if (!holder || instance::className(holder) != "ObjectValue")
        dump::couldntFind();

    auto raw = memory::read<uintptr_t>(holder + valueOffset);
    if (!memory::valid(raw))
        dump::couldntFind();

    auto vtable = memory::read<uintptr_t>(raw);
    if (!memory::inImage(vtable))
        dump::couldntFind();

    dump::add("ObjectValue::Value", valueOffset);
}

}
