#include "dm.hpp"
#include <cmath>
#include <thread>
#include <algorithm>
#include <chrono>
#include <array>
#include <simd/simd.h>
#include <map>

namespace freecam {

// we check if the menu is open because we can't refresh player zoom if we are in the menu
static bool waitMenu(bool open) {
    for (int i = 0; i < 25; ++i) {
        bool value = false;
        if (!localplayer::menuIsOpened(value))
            return false;
        if (value == open)
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    return false;
}

// basically we press O which updates the characters camera to the new min and max zoom distances
static bool refreshZoom() {
    bool open = false;
    if (!localplayer::menuIsOpened(open))
        return false;
    if (!open)
        return input::tap(0x1f); // o

    if (!input::tap(0x35) || !waitMenu(false)) // escape
        return false;

    bool updated = input::tap(0x1f); // o
    bool reopened = input::tap(0x35) && waitMenu(true); // escape
    return updated && reopened;
}

// camera start and stop smoothly like how roblox studios camera is
void Smooth::axis(float seconds, float goal, float& pos, float& velocity) {
    float speed = 1.5f * 6.283185307f;
    float startPos = pos;
    float startVelocity = velocity;
    float difference = goal - startPos;
    float decay = std::exp(-speed * seconds);

    pos = goal + (startVelocity * seconds - difference * (speed * seconds + 1)) * decay;
    velocity = (speed * seconds * (difference * speed - startVelocity) + startVelocity) * decay;
}

visual::Vec3 Smooth::update(float seconds, visual::Vec3 goal) {
    axis(seconds, goal.x, pos.x, velocity.x);
    axis(seconds, goal.y, pos.y, velocity.y);
    axis(seconds, goal.z, pos.z, velocity.z);
    return pos;
}

void Smooth::reset() {
    pos = {};
    velocity = {};
}

static thread_local Saved saved;
static thread_local visual::Vec3 position{};
static thread_local bool active = false;
static thread_local Smooth smooth;

// roblox internally makes your player invisible so this is the only way i can make the player visible by attempting to undo roblox's internal changes :sob:
static void visible(uptr character) {
    auto now = std::chrono::steady_clock::now();
    if (now >= saved.next) {
        std::map<uptr, float> found;
        auto list = instance::children(character);

        for (size_t i = 0; i < list.size(); ++i) {
            auto part = list[i];
            auto children = instance::children(part);
            list.insert(list.end(), children.begin(), children.end());

            if (!basepart::isaBasePart(instance::className(part)))
                continue;

            auto old = saved.parts.find(part);
            if (old != saved.parts.end()) {
                found.emplace(part, old->second);
                continue;
            }

            float value = 0;
            if (memory::read(part + Offsets::BasePart::LocalTransparencyModifier, &value, sizeof(value)) &&
                std::isfinite(value))
                found.emplace(part, value);
        }

        saved.parts = std::move(found);
        saved.next = now + std::chrono::milliseconds(250);
    }

    for (const auto& [part, value] : saved.parts)
        memory::write(part + Offsets::BasePart::LocalTransparencyModifier, 0.0f);
}

/*
// we jump twice because sometimes the first jump doesn't work but the main reason why we jump is because our players legs fall through the ground due to EvaluateStateMachine
static void jump() {
    if (!saved.state)
        return;

    for (int attempt = 0; attempt < 2; ++attempt) {
        for (int i = 0; i < 25; ++i) {
            if (saved.epoch != api::current()->epoch ||
                gov::game(memory::base()) != api::current()->game ||
                localplayer::get().humanoid != saved.humanoid)
                return;

            if (!memory::write(saved.humanoid + Offsets::Humanoid::Jump, true))
                return;

            std::this_thread::sleep_for(std::chrono::milliseconds(4));

            auto state = memory::read<uptr>(saved.humanoid + Offsets::Humanoid::State);
            if (memory::valid(state) && memory::read<int>(state + Offsets::HumanoidState::Id) == 3)
                break;
        }

        if (saved.epoch != api::current()->epoch ||
            gov::game(memory::base()) != api::current()->game ||
            localplayer::get().humanoid != saved.humanoid)
            return;

        if (!memory::write(saved.humanoid + Offsets::Humanoid::Jump, false))
            return;

        if (attempt == 0)
            std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
}
*/

// this saves everything that gets changed
static bool save(const localplayer::Data& player, const basepart::Data& root, const float* frame) {
    Saved data;
    data.player = player.player;
    data.humanoid = player.humanoid;
    data.primitive = player.primitive;
    data.camera = player.cam;
    data.epoch = api::current()->epoch;

    for (size_t i = 0; i < data.frame.size(); ++i) {
        if (!std::isfinite(frame[i]))
            return false;
    }

    if (!memory::read(player.humanoid + Offsets::Humanoid::CameraOffset, &data.offset, sizeof(data.offset)))
        return false;

    if (!memory::read(player.humanoid + Offsets::Humanoid::AutoRotate, &data.rotate, sizeof(data.rotate)))
        return false;

    //if (!memory::read(player.humanoid + Offsets::Humanoid::EvaluateStateMachine, &data.state, sizeof(data.state)))
        //return false;

    if (!memory::read(player.humanoid + Offsets::Humanoid::Walkspeed, &data.speed, sizeof(data.speed)) ||
        !memory::read(player.humanoid + Offsets::Humanoid::WalkspeedCheck, &data.check, sizeof(data.check)) ||
        !memory::read(player.humanoid + Offsets::Humanoid::JumpPower, &data.power, sizeof(data.power)) ||
        !memory::read(player.humanoid + Offsets::Humanoid::JumpHeight, &data.height, sizeof(data.height)))
        return false;

    for (float value : {data.speed, data.check, data.power, data.height}) {
        if (!std::isfinite(value))
            return false;
    }

    if (!memory::read(player.player + Offsets::Player::MinZoomDistance, &data.min, sizeof(data.min)) ||
        !memory::read(player.player + Offsets::Player::MaxZoomDistance, &data.max, sizeof(data.max)))
        return false;

    if (!std::isfinite(data.min) || !std::isfinite(data.max) || data.min < 0 || data.max < data.min)
        return false;

    if (!localplayer::zoom(data.zoom))
        return false;

    if (data.epoch != api::current()->epoch || gov::game(memory::base()) != api::current()->game)
        return false;

    data.zoom = std::clamp(data.zoom, data.min, data.max);
    std::copy_n(frame, data.frame.size(), data.frame.begin());
    position = basepart::world(root, data.offset);
    saved = std::move(data);
    return true;
}

static void restore(const localplayer::Data& player) {
    std::array<float, 12> frame;
    visual::Vec3 offset;
    if (!memory::read(saved.camera + Offsets::Camera::CFrame, frame.data(), sizeof(frame)) ||
        !memory::read(saved.humanoid + Offsets::Humanoid::CameraOffset, &offset, sizeof(offset)))
        return;

    for (float value : frame) {
        if (!std::isfinite(value))
            return;
    }

    auto rotation = [](const auto& value) {
        return simd_quaternion(simd_matrix(
            simd_make_float3(value[0], value[3], value[6]),
            simd_make_float3(value[1], value[4], value[7]),
            simd_make_float3(value[2], value[5], value[8])));
    };

    auto from = rotation(frame);
    auto to = rotation(saved.frame);
    auto start = std::chrono::steady_clock::now();

    while (true) {
        auto local = localplayer::get();
        if (saved.epoch != api::current()->epoch ||
            gov::game(memory::base()) != api::current()->game ||
            local.cam != saved.camera || local.humanoid != saved.humanoid ||
            local.primitive != player.primitive)
            return;

        float seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
        float t = std::clamp(seconds / 0.2f, 0.0f, 1.0f);
        float alpha = t * t * (3.0f - 2.0f * t);
        auto rot = simd_matrix3x3(simd_slerp(from, to, alpha));
        auto next = frame;

        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col)
                next[row * 3 + col] = rot.columns[col][row];

            next[9 + row] += (saved.frame[9 + row] - frame[9 + row]) * alpha;
        }

        visual::Vec3 pos{
            offset.x + (saved.offset.x - offset.x) * alpha,
            offset.y + (saved.offset.y - offset.y) * alpha,
            offset.z + (saved.offset.z - offset.z) * alpha
        };

        if (!memory::write(saved.humanoid + Offsets::Humanoid::CameraOffset, pos) ||
            !memory::write(saved.camera + Offsets::Camera::CFrame, next.data(), sizeof(next)))
            return;

        visible(player.character);

        if (t == 1.0f)
            break;

        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
}

// storation 
void reset() {
    if (active && saved.epoch == api::current()->epoch && gov::game(memory::base()) == api::current()->game) {
        auto player = localplayer::get();
        if (memory::valid(saved.humanoid) && player.humanoid == saved.humanoid) {
            if (player.cam == saved.camera)
                restore(player);
            else
                memory::write(saved.humanoid + Offsets::Humanoid::CameraOffset, saved.offset);
        }

        if (memory::valid(saved.player) && player.player == saved.player) {
            memory::write(saved.player + Offsets::Player::MaxZoomDistance, saved.zoom);
            memory::write(saved.player + Offsets::Player::MinZoomDistance, saved.zoom);
            refreshZoom();

            auto current = localplayer::get();
            if (saved.epoch == api::current()->epoch &&
                gov::game(memory::base()) == api::current()->game &&
                current.player == saved.player) {
                memory::write(saved.player + Offsets::Player::MaxZoomDistance, saved.max);
                memory::write(saved.player + Offsets::Player::MinZoomDistance, saved.min);
                if (current.humanoid == saved.humanoid) {
                    memory::write(saved.humanoid + Offsets::Humanoid::AutoRotate, saved.rotate);
                    memory::write(saved.humanoid + Offsets::Humanoid::Walkspeed, saved.speed);
                    memory::write(saved.humanoid + Offsets::Humanoid::WalkspeedCheck, saved.check);
                    memory::write(saved.humanoid + Offsets::Humanoid::JumpPower, saved.power);
                    memory::write(saved.humanoid + Offsets::Humanoid::JumpHeight, saved.height);
                    //memory::write(saved.humanoid + Offsets::Humanoid::EvaluateStateMachine, saved.state);
                    //jump();
                    for (const auto& [part, value] : saved.parts)
                        memory::write(part + Offsets::BasePart::LocalTransparencyModifier, value);
                }
            }
        }
    }

    active = false;
    saved = {};
    smooth.reset();
}

bool update(float x, float y, float z, float seconds) {
    if (saved.epoch != api::current()->epoch) {
        active = false;
        reset();
    }
    auto player = localplayer::get();
    if (!memory::valid(player.player) || !memory::valid(player.humanoid) ||
        !memory::valid(player.hrp) || !memory::valid(player.primitive) ||
        !memory::valid(player.cam)) {
        return false;
    }

    float frame[12];
    if (!memory::read(player.cam + Offsets::Camera::CFrame, frame, sizeof(frame)))
        return false;

    basepart::Data root{};
    if (!basepart::read(player.hrp, root))
        return false;

    if (player.humanoid != saved.humanoid || player.primitive != saved.primitive || player.cam != saved.camera) {
        reset();
        if (!save(player, root, frame))
            return false;
    }

    if (seconds <= 0)
        smooth.reset();

    auto velocity = smooth.update(seconds, {x, y, z});
    visual::Vec3 move{
        frame[0] * velocity.x - frame[2] * velocity.z,
        frame[3] * velocity.x + velocity.y - frame[5] * velocity.z,
        frame[6] * velocity.x - frame[8] * velocity.z
    };

    float distance = config::current().freecam.speed * seconds;
    visual::Vec3 next{
        position.x + move.x * distance,
        position.y + move.y * distance,
        position.z + move.z * distance
    };

    // keep the follow point in world space so it stays put when the character moves (limnixz recommended this)
    auto offset = basepart::local(root, next);
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y) || !std::isfinite(offset.z))
        return false;
    if (!memory::write(player.humanoid + Offsets::Humanoid::CameraOffset, offset))
        return false;

    position = next;

    bool first = !active;
    active = true;

    if (!memory::write(saved.humanoid + Offsets::Humanoid::Walkspeed, 0.0f) ||
        !memory::write(saved.humanoid + Offsets::Humanoid::WalkspeedCheck, 0.0f) ||
        !memory::write(saved.humanoid + Offsets::Humanoid::JumpPower, 0.0f) ||
        !memory::write(saved.humanoid + Offsets::Humanoid::JumpHeight, 0.0f) ||
        !memory::write(saved.humanoid + Offsets::Humanoid::AutoRotate, false))
        return false;

    if (first) {
        if (!memory::write(saved.player + Offsets::Player::MaxZoomDistance, 0.0f) ||
            !memory::write(saved.player + Offsets::Player::MinZoomDistance, 0.0f))
            return false;
        //memory::write(saved.humanoid + Offsets::Humanoid::EvaluateStateMachine, false);
        visible(player.character);
        if (!refreshZoom())
            return false;
    }

    visible(player.character);

    return true;
}

}
