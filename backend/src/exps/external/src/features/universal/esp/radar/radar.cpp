#include "dm.hpp"
#include <cmath>
#include <algorithm>
#include <atomic>
#include <vector>

namespace radar {

static std::atomic<float> zoomScale{1.0f};
static std::atomic<bool> orbitOn{false};
static std::atomic<bool> dragging{false};
static std::atomic<float> camYaw{0.0f};
static std::atomic<float> camPitch{1.05f};

float zoom() {
    return zoomScale.load(std::memory_order_relaxed);
}

void setZoom(float value) {
    if (!std::isfinite(value))
        return;

    zoomScale.store(std::clamp(value, 0.000001f, 1000000.0f), std::memory_order_relaxed);
}

void pinch(float magnification) {
    if (!std::isfinite(magnification) || magnification == 0.0f)
        return;

    setZoom(zoom() * std::exp(std::clamp(magnification, -1.0f, 1.0f)));
}

bool orbit() {
    return orbitOn.load(std::memory_order_relaxed);
}

void setOrbit(bool on) {
    orbitOn.store(on, std::memory_order_relaxed);
    dragging.store(false, std::memory_order_relaxed);

    if (on) {
        camYaw.store(0.65f, std::memory_order_relaxed);
        camPitch.store(1.05f, std::memory_order_relaxed);
    }
}

bool isDragging() {
    return dragging.load(std::memory_order_relaxed);
}

void setDragging(bool on) {
    dragging.store(on, std::memory_order_relaxed);
}

void drag(float dx, float dy) {
    if (!orbit() || !std::isfinite(dx) || !std::isfinite(dy))
        return;

    float yaw = camYaw.load(std::memory_order_relaxed) - dx * 0.008f;
    float pitch = std::clamp(camPitch.load(std::memory_order_relaxed) + dy * 0.008f, -1.35f, 1.35f);

    camYaw.store(yaw, std::memory_order_relaxed);
    camPitch.store(pitch, std::memory_order_relaxed);
}

static bool cameraDir(float& fx, float& fz) {
    auto cam = localplayer::camera();
    if (!memory::valid(cam))
        return false;

    float frame[12];
    if (!memory::read(cam + Offsets::Camera::CFrame, frame, sizeof(frame)))
        return false;

    fx = -frame[2];
    fz = -frame[8];
    float len = std::sqrt(fx * fx + fz * fz);
    if (!std::isfinite(len) || len < 1e-5f)
        return false;

    fx /= len;
    fz /= len;
    return true;
}

static Point toMap(float dx, float dz, float fx, float fz, float rx, float rz, float range) {
    float fwd = dx * fx + dz * fz;
    float right = dx * rx + dz * rz;

    return {right / range, -(fwd / range)};
}

static bool toOrbit(float dx, float dy, float dz, float yaw, float pitch, float scale, Point& out, float& depth) {
    float cY = std::cos(yaw), sY = std::sin(yaw);
    float cP = std::cos(pitch), sP = std::sin(pitch);
    float rx = dx * cY + dz * sY;
    float rz = -dx * sY + dz * cY;
    float ry2 = dy * cP - rz * sP;
    float rz2 = dy * sP + rz * cP;

    out.x = rx * scale;
    out.y = -ry2 * scale;
    depth = rz2;

    return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(depth);
}

Snapshot update(uintptr_t base) {
    Snapshot out;
    const auto& cfg = config::current().radar;

    if (!cfg.enabled) {
        if (orbit())
            setOrbit(false);
        return out;
    }

    visual::State state{};
    if (!visual::state(base, state) || state.width <= 0 || state.height <= 0)
        return out;

    out.width = state.width;
    out.height = state.height;
    out.zoom = zoom();
    out.orbiting = orbit();
    out.yaw = camYaw.load(std::memory_order_relaxed);
    out.pitch = camPitch.load(std::memory_order_relaxed);

    auto local = localplayer::get();
    if (!memory::valid(local.primitive))
        return out;

    visual::Vec3 origin{};
    if (!memory::read(local.primitive + Offsets::Primitive::Position, &origin, sizeof(origin)))
        return out;

    float fx = 0, fz = 1;
    if (!cameraDir(fx, fz)) {
        fx = 0;
        fz = 1;
    }

    const float rx = -fz;
    const float rz = fx;
    const float range = 200.0f / out.zoom;
    const float scale3d = 1.0f / range;

    if (cfg.players) {
        for (auto player : gov::players()) {
            if (player != local.player && !cfg.allowLocalplayerTeam && checks::sameTeam(player, local.player))
                continue;
            if (checks::skip(player, local.player, {}, false))
                continue;

            auto character = gov::character(player);
            if (!memory::valid(character))
                continue;

            auto root = instance::findFirstChild(character, "HumanoidRootPart");
            auto primitive = memory::read<uintptr_t>(root + Offsets::BasePart::Primitive);
            visual::Vec3 pos{};
            if (!memory::valid(primitive) || !memory::read(primitive + Offsets::Primitive::Position, &pos, sizeof(pos)))
                continue;

            Blip blip{};
            blip.local = player == local.player;
            blip.onRadar = true;
            float color[3] = {0.85f, 0.85f, 0.85f};
            teams::color(player, color);
            blip.color[0] = color[0];
            blip.color[1] = color[1];
            blip.color[2] = color[2];

            float dx = pos.x - origin.x;
            float dy = pos.y - origin.y;
            float dz = pos.z - origin.z;
            blip.height = std::clamp(dy / 12.0f, -1.0f, 1.0f);

            if (out.orbiting) {
                float depth = 0;
                if (!toOrbit(dx, dy, dz, out.yaw, out.pitch, scale3d, blip.at, depth))
                    continue;
                blip.depth = depth;
            } else if (blip.local) {
                blip.at = {0, 0};
                blip.depth = 0;
            } else {
                blip.at = toMap(dx, dz, fx, fz, rx, rz, range);
                blip.at.x = std::clamp(blip.at.x, -1.0f, 1.0f);
                blip.at.y = std::clamp(blip.at.y, -1.0f, 1.0f);
                blip.depth = std::sqrt(dx * dx + dz * dz);
            }
            out.blips.push_back(blip);
            if (config::current().text("radar", "target_display") != "3D_Parts")
                continue;
            for (auto child : instance::children(character)) {
                auto cls = instance::className(child);
                if (cls != "Part" && cls != "MeshPart" && cls != "UnionOperation")
                    continue;
                if (instance::name(child) == "HumanoidRootPart")
                    continue;
                float transparency = 0;
                if (!memory::read(child + Offsets::BasePart::ReadableTransparency, &transparency, sizeof(transparency)) || transparency >= 1.0f)
                    continue;
                basepart::Data part{};
                if (!basepart::read(child, part, 100))
                    continue;
                Box box{};
                uint8_t rgb[3] = {220, 220, 220};
                memory::read(child + Offsets::BasePart::Color, rgb, sizeof(rgb));
                for (int c = 0; c < 3; ++c)
                    box.color[c] = rgb[c] / 255.0f;
                for (int c = 0; c < 3; ++c)
                    box.team[c] = color[c];
                for (int i = 0; i < 8; ++i) {
                    auto world = basepart::world(part, {part.size.x * ((i & 1) ? 0.5f : -0.5f), part.size.y * ((i & 2) ? 0.5f : -0.5f), part.size.z * ((i & 4) ? 0.5f : -0.5f)});
                    if (out.orbiting)
                        box.cornerOk[i] = toOrbit(world.x - origin.x, world.y - origin.y, world.z - origin.z, out.yaw, out.pitch, scale3d, box.corners[i], box.cornerDepth[i]);
                    else {
                        box.corners[i] = toMap(world.x - origin.x, world.z - origin.z, fx, fz, rx, rz, range);
                        box.cornerDepth[i] = -(world.y - origin.y);
                        box.cornerOk[i] = std::isfinite(box.corners[i].x) && std::isfinite(box.corners[i].y);
                    }
                }
                box.onRadar = true;
                out.players.push_back(box);
            }
        }

        if (cfg.humanoids) {
            for (const auto& model : humanoids::models()) {
                auto root = instance::findFirstChild(model.inst, "HumanoidRootPart");
                auto primitive = memory::read<uintptr_t>(root + Offsets::BasePart::Primitive);
                visual::Vec3 pos{};
                if (memory::valid(primitive) && memory::read(primitive + Offsets::Primitive::Position, &pos, sizeof(pos))) {
                    Blip blip{};
                    blip.onRadar = true;
                    float dx = pos.x - origin.x, dy = pos.y - origin.y, dz = pos.z - origin.z;
                    blip.height = std::clamp(dy / 12.0f, -1.0f, 1.0f);
                    if (out.orbiting) {
                        if (!toOrbit(dx, dy, dz, out.yaw, out.pitch, scale3d, blip.at, blip.depth))
                            continue;
                    } else {
                        blip.at = toMap(dx, dz, fx, fz, rx, rz, range);
                        blip.at.x = std::clamp(blip.at.x, -1.0f, 1.0f);
                        blip.at.y = std::clamp(blip.at.y, -1.0f, 1.0f);
                        blip.depth = std::sqrt(dx * dx + dz * dz);
                    }
                    out.blips.push_back(blip);
                }
                if (config::current().text("radar", "target_display") != "3D_Parts")
                    continue;
                for (auto child : instance::children(model.inst)) {
                    auto cls = instance::className(child);
                    if (cls != "Part" && cls != "MeshPart" && cls != "UnionOperation")
                        continue;
                    float transparency = 0;
                    if (!memory::read(child + Offsets::BasePart::ReadableTransparency, &transparency, sizeof(transparency)) || transparency >= 1.0f)
                        continue;
                    basepart::Data part{};
                    if (!basepart::read(child, part, 100))
                        continue;
                    Box box{};
                    uint8_t rgb[3] = {220, 220, 220};
                    memory::read(child + Offsets::BasePart::Color, rgb, sizeof(rgb));
                    for (int c = 0; c < 3; ++c)
                        box.color[c] = rgb[c] / 255.0f;
                    for (int i = 0; i < 8; ++i) {
                        auto world = basepart::world(part, {part.size.x * ((i & 1) ? 0.5f : -0.5f), part.size.y * ((i & 2) ? 0.5f : -0.5f), part.size.z * ((i & 4) ? 0.5f : -0.5f)});
                        if (out.orbiting)
                            box.cornerOk[i] = toOrbit(world.x - origin.x, world.y - origin.y, world.z - origin.z, out.yaw, out.pitch, scale3d, box.corners[i], box.cornerDepth[i]);
                        else {
                            box.corners[i] = toMap(world.x - origin.x, world.z - origin.z, fx, fz, rx, rz, range);
                            box.cornerDepth[i] = -(world.y - origin.y);
                            box.cornerOk[i] = std::isfinite(box.corners[i].x) && std::isfinite(box.corners[i].y);
                        }
                    }
                    box.onRadar = true;
                    out.players.push_back(box);
                }
            }
        }
    }

    if (cfg.buildings) {
        std::shared_ptr<const std::vector<basepart::Data>> parts;
        {
            auto* client = api::current();
            if (!client)
                return out;
            std::lock_guard hold(client->wall);
            parts = client->radarParts;
            if (!parts)
                parts = client->walls;
        }
        if (!parts)
            parts = std::make_shared<const std::vector<basepart::Data>>();

        out.boxes.reserve(parts->size());
        static constexpr float kFoot[4][2] = {
            {-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f},
        };

        for (const auto& part : *parts) {
            float dx = part.pos.x - origin.x;
            float dz = part.pos.z - origin.z;
            float dist = std::sqrt(dx * dx + dz * dz);
            float radius = std::sqrt(part.size.x * part.size.x + part.size.y * part.size.y + part.size.z * part.size.z) * 0.5f;
            if (radius < 0.08f)
                continue;

            Box box{};
            box.roof = !out.orbiting && part.pos.y - part.size.y * 0.5f > origin.y;
            box.fade = box.roof && dist - radius <= 300.0f;
            box.color[0] = std::clamp(part.color[0], 0.05f, 1.0f);
            box.color[1] = std::clamp(part.color[1], 0.05f, 1.0f);
            box.color[2] = std::clamp(part.color[2], 0.05f, 1.0f);
            box.fill = true;

            if (out.orbiting) {
                float depthSum = 0;
                int ok = 0;
                for (int i = 0; i < 8; ++i) {
                    auto world = basepart::world(part, {
                        part.size.x * ((i & 1) ? 0.5f : -0.5f),
                        part.size.y * ((i & 2) ? 0.5f : -0.5f),
                        part.size.z * ((i & 4) ? 0.5f : -0.5f),
                    });
                    float depth = 0;
                    if (toOrbit(world.x - origin.x, world.y - origin.y, world.z - origin.z,
                                out.yaw, out.pitch, scale3d, box.corners[i], depth)) {
                        box.cornerOk[i] = true;
                        box.cornerDepth[i] = depth;
                        depthSum += depth;
                        ++ok;
                    }
                }
                if (ok < 3)
                    continue;
                box.depth = depthSum / static_cast<float>(ok);
                box.onRadar = true;
            } else {
                int ok = 0;
                for (int i = 0; i < 4; ++i) {
                    auto world = basepart::world(part, {
                        part.size.x * kFoot[i][0],
                        part.size.y * 0.5f,
                        part.size.z * kFoot[i][1],
                    });
                    box.corners[i] = toMap(world.x - origin.x, world.z - origin.z, fx, fz, rx, rz, range);
                    box.cornerDepth[i] = -(world.y - origin.y);
                    box.cornerOk[i] = std::isfinite(box.corners[i].x) && std::isfinite(box.corners[i].y);
                    if (box.cornerOk[i])
                        ++ok;
                }
                if (ok < 2)
                    continue;
                box.depth = dist;
                box.onRadar = true;
            }
            out.boxes.push_back(box);
        }

    }

    std::sort(out.boxes.begin(), out.boxes.end(), [](const Box& a, const Box& b) {
        return a.depth > b.depth;
    });

    return out;
}

}
