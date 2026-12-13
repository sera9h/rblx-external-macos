#include "dm.hpp"

namespace tptoplayer {

Result set(const std::string& username) {
    if (!api::ready())
        return Result::Unavailable;

    auto local = localplayer::get();
    if (!memory::valid(local.primitive))
        return Result::Unavailable;

    uintptr_t part = 0;
    for (auto player : gov::players()) {
        if (instance::name(player) == username) {
            part = instance::findFirstChild(gov::character(player), "HumanoidRootPart");
            break;
        }
    }

    if (!memory::valid(part))
        return Result::Missing;

    auto primitive = memory::read<uintptr_t>(part + Offsets::BasePart::Primitive);
    float frame[12];
    if (!memory::valid(primitive) || !memory::read(primitive + Offsets::Primitive::CFrame, frame, sizeof(frame)))
        return Result::Unavailable;

    frame[10] += 3.0f;
    return localplayer::moveTo(local, frame) ? Result::Done : Result::Failed;
}

}
