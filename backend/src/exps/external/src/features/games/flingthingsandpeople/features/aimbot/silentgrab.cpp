#include "dm.hpp"
#include <limits>

namespace games::flingthingsandpeople::features::aimbot {

bool pick(uptr& target, visual::Vec3& point) {
    if (!games::flingthingsandpeople::active())
        return false;

    auto player = localplayer::get();
    if (!memory::valid(player.player) || !memory::valid(player.cam))
        return false;

    float frame[12];
    if (!memory::read(player.cam + Offsets::Camera::CFrame, frame, sizeof(frame)))
        return false;

    visual::Vec3 origin{frame[9], frame[10], frame[11]};
    visual::State state{};
    if (!visual::state(memory::base(), state))
        return false;

    bool byPlayer = config::current().aimbot.closestTo == "Player";
    bool hybrid = config::current().aimbot.closestTo == "Hybrid";
    visual::Vec3 position{};
    if ((byPlayer || hybrid) &&
        (!memory::valid(player.primitive) ||
        !memory::read(player.primitive + Offsets::Primitive::Position, &position, sizeof(position))))
        return false;

    visual::Vec2 cursor{state.width * 0.5f, state.height * 0.5f};
    if (!byPlayer && !input::position(state, cursor))
        return false;

    uptr picked = 0;
    visual::Vec3 best{};
    float distance2 = std::numeric_limits<float>::infinity();
    bool locked = target && config::current().aimbot.lockOn && ::aimbot::held();

    auto check = [&](uptr identity, uptr character, uptr humanoid) {
        if ((locked && identity != target) || !memory::valid(character) || !checks::alive(humanoid))
            return;

        uptr part = 0;
        for (const char* name : {"HumanoidRootPart", "Torso", "Head"}) {
            part = instance::findFirstChild(character, name);
            if (memory::valid(part))
                break;
        }

        auto primitive = memory::read<uptr>(part + Offsets::BasePart::Primitive);
        if (!memory::valid(primitive) || !memory::read(primitive + Offsets::Primitive::Position, &best, sizeof(best)))
            return;

        visual::Vec2 screen{};
        if (!visual::project(state, best, screen) || screen.x < 0 ||
            screen.x > state.width || screen.y < 0 || screen.y > state.height)
            return;

        float x = screen.x - cursor.x;
        float y = screen.y - cursor.y;
        float value = ::aimbot::rank(x * x + y * y, ::aimbot::distance(position, best), state);
        if (!std::isfinite(value) || value >= distance2 || !wallcheck::visible(origin, best))
            return;

        distance2 = value;
        picked = identity;
        point = best;
    };

    for (auto other : gov::players()) {
        if (other == player.player || (config::current().aimbot.teamcheck && checks::sameTeam(other, player.player)))
            continue;
        if (checks::skip(other, player.player, config::current().whitelist.aimbot, config::current().aimbot.friendcheck))
            continue;

        auto character = gov::character(other);
        check(other, character, gov::humanoid(character));
    }

    if (config::current().aimbot.humanoids) {
        for (const auto& model : humanoids::models())
            check(model.inst, model.inst, model.humanoid);
    }

    if (locked && !picked)
        return false;

    target = picked;
    return picked != 0;
}


}
