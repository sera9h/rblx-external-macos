#include "dm.hpp"
#include "../smoothing.hpp"

namespace aimbot {

bool cameraMode(uptr base, uptr& target) {
    visual::State state{};
    if (!visual::state(base, state))
        return false;

    visual::Vec2 center{state.width * 0.5f, state.height * 0.5f};
    visual::Vec3 point{};
    if (!pick(target, state, center, point) || !humanize(target, point))
        return false;

    point = filterAim(target, point, predictionLead(point));
    return input::focused() && camera::aim(localplayer::get().cam, point, smoothStep());
}

}
