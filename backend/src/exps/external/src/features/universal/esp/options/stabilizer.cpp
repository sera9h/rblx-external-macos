#include <chrono>
#include <cmath>
#include <algorithm>
#include <unordered_map>
#include "dm.hpp"

// i'm tryna prevent the fuckass jittering issue by smoothing shit and it's barely even working
// also, the stabilization will be toggleable later on but enabled by default
// -falrux

namespace esp::stabilizer {


// this checks if the hrp stopped moving
// i COULD check the humanoid state and i might do that later on if I decide to
static bool idle(uintptr_t hrp) {
    auto primitive = memory::read<uintptr_t>(hrp + Offsets::BasePart::Primitive);
    if (!memory::valid(primitive))
        return false;

    visual::Vec3 velocity{};
    if (!memory::read(primitive + Offsets::Primitive::AssemblyLinearVelocity, &velocity, sizeof(velocity)))
        return false;

    float speed = velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z;
    constexpr float limit = 0.5f;
    return std::isfinite(speed) && speed <= limit * limit;
}

// this is to save the idle body
static bool capture(uintptr_t character, uintptr_t humanoid, uintptr_t hrpInst, rig::Type type, const basepart::Data& hrp, Pose& out) {
    Pose pose;

    for (auto part : instance::children(character)) {
        if (!rig::bodyPart(instance::name(part), type))
            continue;

        basepart::Data data{};
        if (!basepart::read(part, data))
            return false;

        basepart::Data saved{};
        saved.pos = basepart::local(hrp, data.pos);
        saved.size = data.size;
        basepart::localRotation(hrp, data, saved.rotation);
        pose.parts.push_back(saved);
    }

    size_t expected = type == rig::Type::R6 ? 6 : 15;
    if (pose.parts.size() != expected)
        return false;

    pose.character = character;
    pose.humanoid = humanoid;
    pose.hrp = hrpInst;
    pose.hrpPos = hrp.pos;
    pose.ready = true;
    out = std::move(pose);
    return true;
}

static void smoothenHrp(Pose& pose, basepart::Data& hrp, float dt) {
    if (!config::current().esp.smoothing)
        return;

    visual::Vec3 change{
        hrp.pos.x - pose.hrpPos.x,
        hrp.pos.y - pose.hrpPos.y,
        hrp.pos.z - pose.hrpPos.z
    };
    float distance = change.x * change.x + change.y * change.y + change.z * change.z;
    constexpr float snap = 8.0f;
    if (!std::isfinite(distance) || distance > snap * snap) {
        pose.hrpPos = hrp.pos;
        return;
    }

    // frame-rate independent smoothing
    constexpr float smoothing = 0.2f;
    float follow = 1.0f - std::pow(smoothing, std::clamp(dt * 60.0f, 0.0f, 4.0f));
    pose.hrpPos.x += change.x * follow;
    pose.hrpPos.y += change.y * follow;
    pose.hrpPos.z += change.z * follow;
    hrp.pos = pose.hrpPos;
}

// this moves the saved body with the hrp
static bool project(const Pose& pose, const basepart::Data& hrp, const visual::State& state, Rect& out, std::vector<visual::Vec3>* hull) {
    bool first = true;

    for (const auto& saved : pose.parts) {
        basepart::Data part{};
        part.pos = basepart::world(hrp, saved.pos);
        part.size = saved.size;
        basepart::worldRotation(hrp, saved, part.rotation);

        Rect box;
        if (!partBox(part, state, box))
            return false;
        addBox(out, box, first);
        if (hull)
            corners(part, *hull);
    }

    return !first;
}

bool box(uintptr_t inst, uintptr_t character, uintptr_t humanoid, rig::Type type, const visual::State& state, Rect& out, std::vector<visual::Vec3>* hull) {
    auto hrpInst = instance::findFirstChild(character, "HumanoidRootPart");
    if (!memory::valid(hrpInst))
        return false;

    basepart::Data hrp{};
    if (!basepart::read(hrpInst, hrp))
        return false;

    auto& pose = api::current()->poses[inst];
    bool changed = pose.character != character;
    changed = changed || pose.humanoid != humanoid;
    changed = changed || pose.hrp != hrpInst;
    if (changed) {
        // player prob respawned
        pose = {};
        pose.character = character;
        pose.humanoid = humanoid;
        pose.hrp = hrpInst;
    }

    auto now = std::chrono::steady_clock::now();
    float dt = pose.last == std::chrono::steady_clock::time_point{} ? 0.0f
        : std::min(std::chrono::duration<float>(now - pose.last).count(), 0.25f);
    pose.last = now;

    if (!pose.ready) {
        if (idle(hrpInst))
            pose.idleTime += dt;
        else
            pose.idleTime = 0;

        if (pose.idleTime >= 0.1f)
            capture(character, humanoid, hrpInst, type, hrp, pose);
    }
    if (!pose.ready)
        return false;

    smoothenHrp(pose, hrp, dt);
    return project(pose, hrp, state, out, hull);
}

void clear() {
    api::current()->poses.clear();
}

void clean(const std::vector<uintptr_t>& instances) {
    auto& poses = api::current()->poses;
    for (auto it = poses.begin(); it != poses.end();) {
        if (std::find(instances.begin(), instances.end(), it->first) == instances.end())
            it = poses.erase(it);
        else
            it++;
    }
}

}
