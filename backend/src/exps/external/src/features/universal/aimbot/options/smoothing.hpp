#pragma once
#include "dm.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>

namespace aimbot {

// fraction of the remaining distance to cover this step (time based)
// 0 = snap, 50 ~ 0.1 s, 100 ~ 0.4 s
// aim point filter: removes jitter and leads by the target's velocity
// resets on target change or teleport
inline visual::Vec3 filterAim(uintptr_t target, const visual::Vec3& raw, float lead = 0.0f) {
    using clock = std::chrono::steady_clock;
    struct State {
        uintptr_t target = 0;
        bool ready = false;
        visual::Vec3 pos{};
        visual::Vec3 vel{};
        visual::Vec3 lastRaw{};
        clock::time_point last{};
        clock::time_point changed{};
    };
    static thread_local State f;

    constexpr float positionTau = 0.045f; // seconds: how much jitter gets smoothed out
    constexpr float velocityTau = 0.12f;
    constexpr float maxSpeed = 120.0f;    // studs/s, ignore anything faster (teleports, glitches)

    auto now = clock::now();
    float dt = f.ready ? std::chrono::duration<float>(now - f.last).count() : 0.0f;
    float jump = (raw.x - f.pos.x) * (raw.x - f.pos.x) + (raw.y - f.pos.y) * (raw.y - f.pos.y) + (raw.z - f.pos.z) * (raw.z - f.pos.z);
    if (!f.ready || f.target != target || dt > 0.25f || !std::isfinite(jump) || jump > 10.0f * 10.0f) {
        f = {};
        f.target = target;
        f.ready = true;
        f.pos = f.lastRaw = raw;
        f.last = f.changed = now;
        return raw;
    }
    f.last = now;

    // only measure velocity when the position actually changed
    if (raw.x != f.lastRaw.x || raw.y != f.lastRaw.y || raw.z != f.lastRaw.z) {
        float span = std::chrono::duration<float>(now - f.changed).count();
        if (span > 0.0005f && span < 0.25f) {
            visual::Vec3 measured{(raw.x - f.lastRaw.x) / span, (raw.y - f.lastRaw.y) / span, (raw.z - f.lastRaw.z) / span};
            float k = 1.0f - std::exp(-span / velocityTau);
            f.vel.x += (measured.x - f.vel.x) * k;
            f.vel.y += (measured.y - f.vel.y) * k;
            f.vel.z += (measured.z - f.vel.z) * k;
        }
        f.lastRaw = raw;
        f.changed = now;
    } else if (std::chrono::duration<float>(now - f.changed).count() > 0.2f) {
        f.vel = {};
    }

    float speed = std::sqrt(f.vel.x * f.vel.x + f.vel.y * f.vel.y + f.vel.z * f.vel.z);
    if (!std::isfinite(speed) || speed > maxSpeed)
        f.vel = {};

    float k = 1.0f - std::exp(-dt / positionTau);
    f.pos.x += (raw.x - f.pos.x) * k;
    f.pos.y += (raw.y - f.pos.y) * k;
    f.pos.z += (raw.z - f.pos.z) * k;

    // lead by the filter delay, plus the prediction time
    float ahead = positionTau + lead;
    return {f.pos.x + f.vel.x * ahead, f.pos.y + f.vel.y * ahead, f.pos.z + f.vel.z * ahead};
}

// prediction: seconds until the bullet reaches the target (travel time + ping)
inline float predictionLead(const visual::Vec3& point) {
    const auto& cfg = config::current();
    if (!cfg.boolean("aimbot", "prediction"))
        return 0.0f;

    float lead = std::max(cfg.number("aimbot", "prediction_ping"), 0.0f) / 1000.0f;
    float speed = cfg.number("aimbot", "bullet_speed");
    visual::Vec3 eye{};
    auto cam = localplayer::get().cam;
    if (speed > 0.0f && memory::valid(cam) && memory::read(cam + Offsets::Camera::CFrame + 9 * sizeof(float), &eye, sizeof(eye))) {
        float dx = point.x - eye.x, dy = point.y - eye.y, dz = point.z - eye.z;
        float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (std::isfinite(distance))
            lead += distance / speed;
    }
    return std::clamp(lead, 0.0f, 1.0f);
}

// human touch, per lock: wait a reaction delay before aiming at a new target,
// and aim at a random point near the part instead of its exact center.
// returns false while the delay is still running.
inline bool humanize(uintptr_t target, visual::Vec3& point) {
    using clock = std::chrono::steady_clock;
    struct State {
        uintptr_t target = 0;
        clock::time_point locked{};
        clock::time_point seen{};
        float delay = 0.0f;
        visual::Vec3 offset{};
    };
    static thread_local State h;
    static thread_local std::mt19937 rng{std::random_device{}()};

    const auto& cfg = config::current();
    auto now = clock::now();
    // a new lock: another target, or the same one after letting go of the trigger
    bool fresh = target != h.target || std::chrono::duration<float>(now - h.seen).count() > 0.15f;
    h.seen = now;
    if (fresh) {
        std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
        std::uniform_real_distribution<float> vary(0.8f, 1.2f);

        h.target = target;
        h.locked = now;
        // reaction delay in ms, varied by +/-20% each lock so it isn't always the same
        h.delay = std::clamp(cfg.number("aimbot", "reaction_delay"), 0.0f, 1000.0f) / 1000.0f * vary(rng);

        // aim spread in %: 100% = up to 0.6 studs from the part's center (about half a head)
        float radius = std::clamp(cfg.number("aimbot", "aim_spread"), 0.0f, 100.0f) / 100.0f * 0.6f;
        visual::Vec3 dir{};
        float length = 0.0f;
        for (int i = 0; i < 8 && (length <= 0.0f || length > 1.0f); ++i) {
            dir = {unit(rng), unit(rng), unit(rng)};
            length = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
        }
        if (!(length > 0.0f && length <= 1.0f))
            dir = {};
        h.offset = {dir.x * radius, dir.y * radius, dir.z * radius};
    }

    if (std::chrono::duration<float>(now - h.locked).count() < h.delay)
        return false;

    point.x += h.offset.x;
    point.y += h.offset.y;
    point.z += h.offset.z;
    return true;
}

inline float smoothStep() {
    using clock = std::chrono::steady_clock;
    static thread_local clock::time_point last{};

    auto now = clock::now();
    float dt = last == clock::time_point{} ? 1.0f / 60.0f : std::chrono::duration<float>(now - last).count();
    last = now;
    if (!(dt > 0.0f) || dt > 0.1f)
        dt = 1.0f / 60.0f;

    float smoothness = std::clamp(config::current().aimbot.smoothness, 0.0f, 100.0f);
    if (smoothness <= 0.0f)
        return 1.0f;

    float t = smoothness / 100.0f;
    float tau = 0.01f + t * t * 0.4f;
    return 1.0f - std::exp(-dt / tau);
}

}
