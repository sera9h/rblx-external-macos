#include "dm.hpp"
#include <chrono>
#include <memory>
#include <algorithm>
#include <thread>
#include <cmath>
#include <unordered_set>
#include <unordered_map>
#include <mutex>

namespace wallcheck {

using Scene = std::shared_ptr<const std::vector<basepart::Data>>;
static void save(Scene walls, Scene radar, uint64_t epoch, bool keepWalls, bool keepRadar) {
    auto* client = api::current();
    std::lock_guard hold(client->wall);
    if (client->epoch != epoch)
        return;
    client->walls = keepWalls ? std::move(walls) : Scene{};
    client->radarParts = keepRadar ? std::move(radar) : Scene{};
}

static bool finite(const basepart::Data& part) {
    for (float value : {part.pos.x, part.pos.y, part.pos.z, part.size.x, part.size.y, part.size.z}) {
        if (!std::isfinite(value))
            return false;
    }
    for (float value : part.rotation) {
        if (!std::isfinite(value))
            return false;
    }
    return true;
}

static bool readWall(uintptr_t inst, basepart::Data& part) {
    auto primitive = memory::read<uintptr_t>(inst + Offsets::BasePart::Primitive);
    if (!memory::valid(primitive))
        return false;

    uint8_t flags = 0;
    float transparency = 0;
    if (!memory::read(primitive + Offsets::Primitive::Flags, &flags, sizeof(flags)) ||
        !(flags & Offsets::PrimitiveFlags::CanCollide))
        return false;
    if (!memory::read(inst + Offsets::BasePart::ReadableTransparency, &transparency, sizeof(transparency)) ||
        !std::isfinite(transparency) || transparency >= 1)
        return false;
    if (!basepart::read(inst, part, 10000) || !finite(part))
        return false;
    return true;
}

static bool readRadar(uintptr_t inst, basepart::Data& part) {
    auto primitive = memory::read<uintptr_t>(inst + Offsets::BasePart::Primitive);
    if (!memory::valid(primitive))
        return false;

    float transparency = 0;
    if (!memory::read(inst + Offsets::BasePart::ReadableTransparency, &transparency, sizeof(transparency)) || !std::isfinite(transparency) || transparency >= 1.0f)
        return false;
    if (!basepart::read(inst, part, 1000000) || !finite(part))
        return false;
    float longest = std::max({part.size.x, part.size.y, part.size.z});
    if (longest < 0.12f)
        return false;

    uint8_t rgb[4] = {192, 198, 210, 0};
    if (memory::read(inst + Offsets::BasePart::Color, rgb, 3)) {
        part.color[0] = rgb[0] / 255.0f;
        part.color[1] = rgb[1] / 255.0f;
        part.color[2] = rgb[2] / 255.0f;
    }
    return true;
}

struct ScenePair {
    Scene walls;
    Scene radar;
};

static ScenePair parts(bool wallsOn, bool radarOn) {
    ScenePair out;
    if (!wallsOn && !radarOn)
        return out;

    auto workspace = services::WorkspaceService();
    if (!memory::valid(workspace))
        return out;

    auto walls = wallsOn ? std::make_shared<std::vector<basepart::Data>>() : nullptr;
    auto radar = radarOn ? std::make_shared<std::vector<basepart::Data>>() : nullptr;
    std::vector<uintptr_t> pending{workspace};
    std::unordered_set<uintptr_t> characters;
    std::unordered_set<uintptr_t> seen;
    for (auto player : gov::players())
        characters.insert(gov::character(player));
    if (config::current().triggerbot.humanoids || config::current().aimbot.humanoids || config::current().esp.humanoids) {
        for (const auto& model : humanoids::models())
            characters.insert(model.inst);
    }

    while (!pending.empty()) {
        auto inst = pending.back();
        pending.pop_back();
        if (!memory::valid(inst) || characters.count(inst) || !seen.insert(inst).second)
            continue;

        if (basepart::isaBasePart(instance::className(inst))) {
            if (walls) {
                basepart::Data part{};
                if (readWall(inst, part))
                    walls->push_back(part);
            }
            if (radar) {
                basepart::Data part{};
                if (readRadar(inst, part))
                    radar->push_back(part);
            }
        }

        auto children = instance::children(inst);
        pending.insert(pending.end(), children.begin(), children.end());
    }

    out.walls = walls;
    out.radar = radar;
    return out;
}

static bool hit(const basepart::Data& part, const visual::Vec3& origin, const visual::Vec3& direction, float distance) {
    auto pos = basepart::local(part, origin);
    auto ray = basepart::localVector(part, direction);
    float p[] = {pos.x, pos.y, pos.z};
    float d[] = {ray.x, ray.y, ray.z};
    float half[] = {part.size.x * 0.5f, part.size.y * 0.5f, part.size.z * 0.5f};
    float near = 0;
    float far = distance;

    for (int i = 0; i < 3; i++) {
        if (std::abs(d[i]) < 0.00001f) {
            if (p[i] < -half[i] || p[i] > half[i])
                return false;
            continue;
        }

        float first = (-half[i] - p[i]) / d[i];
        float second = (half[i] - p[i]) / d[i];
        if (first > second)
            std::swap(first, second);
        near = std::max(near, first);
        far = std::min(far, second);
        if (near > far)
            return false;
    }

    return near > 0.05f && near < distance;
}

// walls loaded at least once (visible() says false until then)
bool ready() {
    auto* client = api::current();
    std::lock_guard hold(client->wall);
    return client->walls != nullptr;
}

bool visible(const visual::Vec3& origin, const visual::Vec3& target) {
    Scene parts;
    {
        auto* client = api::current();
        std::lock_guard hold(client->wall);
        parts = client->walls;
    }
    if (!parts)
        return false;

    visual::Vec3 direction{target.x - origin.x, target.y - origin.y, target.z - origin.z};
    float distance = std::sqrt(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
    if (!std::isfinite(distance) || distance < 0.0001f)
        return false;
    direction.x /= distance;
    direction.y /= distance;
    direction.z /= distance;

    for (const auto& part : *parts) {
        if (hit(part, origin, direction, distance))
            return false;
    }
    return true;
}

int run(bool) {
    while (true) {
        bool ready = api::ready();
        const auto& aim = config::current().aimbot;
        const auto& radar = config::current().radar;
        bool checking = features::on(features::Name::Aimbot) && (aim.wallcheck || aimbot::silent());
        bool espCheck = features::on(features::Name::Esp) && config::current().boolean("esp", "visible_check");
        bool wallsOn = features::on(features::Name::Triggerbot) || checking || espCheck;
        bool radarOn = radar.enabled && radar.buildings;
        if (!ready || (!wallsOn && !radarOn)) {
            auto* client = api::current();
            std::lock_guard hold(client->wall);
            client->walls = {};
            client->radarParts = {};
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            continue;
        }

        auto epoch = api::current()->epoch.load();
        auto scene = parts(wallsOn, radarOn);
        save(std::move(scene.walls), std::move(scene.radar), epoch, wallsOn, radarOn);
        std::this_thread::sleep_for(std::chrono::milliseconds(radarOn ? 200 : 500));
    }
}

}
