#include "dm.hpp"
#include "../smoothing.hpp"

namespace aimbot {

// locked mouse: aim by sending mouse movement, for games whose own camera script
// overwrites the camera (camera mode) and that keep the cursor locked (mouse mode).
bool relativeMode(uptr base, uptr& target) {
    visual::State state{};
    if (!visual::state(base, state))
        return false;

    visual::Vec2 center{state.width * 0.5f, state.height * 0.5f};
    visual::Vec3 point{};
    if (!pick(target, state, center, point) || !humanize(target, point))
        return false;

    point = filterAim(target, point, predictionLead(point));
    visual::Vec2 screen{};
    if (!visual::project(state, point, screen))
        return false;

    // mouse speed: how far the mouse moves per pixel the target is off center.
    // depends on the in-game sensitivity, so it's a setting. the step is capped because
    // the game only sees the movement on its next frame (we run several times per frame).
    float speed = std::clamp(config::current().number("aimbot", "mouse_speed"), 1.0f, 200.0f) / 100.0f;
    float step = std::min(smoothStep(), 0.2f) * speed;
    return input::nudge((screen.x - center.x) * step, (screen.y - center.y) * step);
}

}
