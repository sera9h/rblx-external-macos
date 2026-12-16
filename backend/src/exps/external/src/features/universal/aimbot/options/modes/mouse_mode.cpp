#include "dm.hpp"
#include "../smoothing.hpp"

namespace aimbot {

bool mouseMode(uptr base, uptr& target) {
    visual::State state{};
    if (!visual::state(base, state))
        return false;

    visual::Vec2 center{};
    if (!input::position(state, center))
        return false;

    visual::Vec3 point{};
    if (!pick(target, state, center, point) || !humanize(target, point))
        return false;

    point = filterAim(target, point, predictionLead(point));
    visual::Vec2 screen{};
    if (!visual::project(state, point, screen))
        return false;

    // smoothing: move the cursor only part of the way towards the target this step
    float alpha = smoothStep();
    screen.x = center.x + (screen.x - center.x) * alpha;
    screen.y = center.y + (screen.y - center.y) * alpha;
    return input::move(state, screen);
}

}
