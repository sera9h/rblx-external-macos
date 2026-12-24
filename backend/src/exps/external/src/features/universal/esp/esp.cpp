#include <chrono>
#include <cmath>
#include <algorithm>
#include <limits>
#include <unordered_map>
#include "dm.hpp"

namespace esp {

namespace stabilizer {

bool box(uintptr_t inst, uintptr_t character, uintptr_t humanoid, rig::Type rigType, const visual::State& state, Rect& out, std::vector<visual::Vec3>* hull);
void clean(const std::vector<uintptr_t>& instances);
void clear();

}

bool partBox(const basepart::Data& part, const visual::State& state, Rect& out) {
    float left = std::numeric_limits<float>::max();
    float top = left;
    float right = -left;
    float bottom = -left;

    for (int i = 0; i < 8; i++) {
        visual::Vec3 p{
            part.size.x * ((i & 1) ? 0.5f : -0.5f),
            part.size.y * ((i & 2) ? 0.5f : -0.5f),
            part.size.z * ((i & 4) ? 0.5f : -0.5f)
        };
        auto at = basepart::world(part, p);
        visual::Vec2 point{};
        if (!visual::project(state, at, point))
            return false;

        left = std::min(left, point.x);
        top = std::min(top, point.y);
        right = std::max(right, point.x);
        bottom = std::max(bottom, point.y);
    }

    out = {left, top, right - left, bottom - top};
    return true;
}

void corners(const basepart::Data& part, std::vector<visual::Vec3>& out) {
    for (int i = 0; i < 8; i++) {
        visual::Vec3 p{
            part.size.x * ((i & 1) ? 0.5f : -0.5f),
            part.size.y * ((i & 2) ? 0.5f : -0.5f),
            part.size.z * ((i & 4) ? 0.5f : -0.5f)
        };
        out.push_back(basepart::world(part, p));
    }
}

// torso to torso, clipped to the screen edge
static bool tracerPoints(const visual::State& state, const visual::Vec3& from, const visual::Vec3& to, visual::Vec2 out[2]) {
    if (!visual::project(state, from, out[0])) out[0] = {state.width * 0.5f, state.height * 0.5f};
    out[0].x = std::clamp(out[0].x, 0.0f, state.width);
    out[0].y = std::clamp(out[0].y, 0.0f, state.height);
    if (!visual::project(state, to, out[1])) {
        const float* m = state.matrix;
        float x = to.x * m[0] + to.y * m[1] + to.z * m[2] + m[3];
        float y = to.x * m[4] + to.y * m[5] + to.z * m[6] + m[7];
        float len = std::max(std::abs(x), std::abs(y));
        if (len < 0.0001f) { y = -1; len = 1; }
        out[1] = {state.width * (0.5f + 2 * x / len), state.height * (0.5f - 2 * y / len)};
    }
    auto& a = out[0];
    auto& b = out[1];
    float dx = b.x - a.x, dy = b.y - a.y;
    if (!std::isfinite(dx) || !std::isfinite(dy))
        return false;
    if (b.x < 0 || b.x > state.width || b.y < 0 || b.y > state.height) {
        float t = 1;
        if (dx > 0) t = std::min(t, (state.width - a.x) / dx);
        if (dx < 0) t = std::min(t, -a.x / dx);
        if (dy > 0) t = std::min(t, (state.height - a.y) / dy);
        if (dy < 0) t = std::min(t, -a.y / dy);
        b = {a.x + dx * std::clamp(t, 0.0f, 1.0f), a.y + dy * std::clamp(t, 0.0f, 1.0f)};
    }
    return true;
}

static bool validBox(const Rect& box, float width, float height) {
    if (box.width <= 0 || box.height <= 0)
        return false;
    if (box.x + box.width < 0 || box.y + box.height < 0)
        return false;
    if (box.x > width || box.y > height)
        return false;
    return box.width <= width * 2 && box.height <= height * 2;
}

// head center + its on-screen radius
static void projectHead(const visual::State& state, Frame& frame) {
    visual::Vec2 center{}, top{};
    frame.hasHead = visual::project(state, frame.head3, center) &&
                    visual::project(state, {frame.head3.x, frame.head3.y + frame.headSize3, frame.head3.z}, top);
    if (!frame.hasHead)
        return;
    frame.head = center;
    frame.headRadius = std::hypot(top.x - center.x, top.y - center.y);
}

// re-project a frame with a newer camera (draw thread)
bool reproject(Frame& frame, const visual::State& state) {
    frame.width = state.width;
    frame.height = state.height;

    if (!frame.hull.empty()) {
        float left = std::numeric_limits<float>::max(), top = left, right = -left, bottom = -left;
        bool ok = true;
        for (const auto& p : frame.hull) {
            visual::Vec2 s{};
            if (!visual::project(state, p, s)) {
                ok = false;
                break;
            }
            left = std::min(left, s.x);
            top = std::min(top, s.y);
            right = std::max(right, s.x);
            bottom = std::max(bottom, s.y);
        }
        if (ok) {
            frame.box = {left, top, right - left, bottom - top};
            frame.visible = validBox(frame.box, state.width, state.height);
        } else {
            frame.visible = false;
        }
    }

    if (frame.box3dWorld) {
        frame.box3d = false;
        for (int i = 0; i < 8; i++) {
            if (visual::project(state, frame.corners3[i], frame.corners[i]))
                frame.box3d = true;
            else
                frame.corners[i] = {NAN, NAN};
        }
    }

    if (!frame.bones3.empty()) {
        frame.bones.clear();
        for (const auto& [a, b] : frame.bones3) {
            visual::Vec2 p{}, q{};
            if (visual::project(state, a, p) && visual::project(state, b, q))
                frame.bones.emplace_back(p, q);
        }
    }

    if (frame.tracerWorld)
        frame.hasTracer = tracerPoints(state, frame.tracerFrom, frame.tracerTo, frame.tracer);

    if (frame.headWorld)
        projectHead(state, frame);

    return frame.visible;
}

void addBox(Rect& out, const Rect& box, bool& first) {
    if (first) {
        out = box;
        first = false;
        return;
    }

    float right = std::max(out.x + out.width, box.x + box.width);
    float bottom = std::max(out.y + out.height, box.y + box.height);
    out.x = std::min(out.x, box.x);
    out.y = std::min(out.y, box.y);
    out.width = right - out.x;
    out.height = bottom - out.y;
}

static void geometry(uintptr_t character, rig::Type type, const visual::State& state, Frame& out) {
    std::unordered_map<std::string, basepart::Data> points;

    auto finite = [](const basepart::Data& part) {
        if (!std::isfinite(part.pos.x) || !std::isfinite(part.pos.y) || !std::isfinite(part.pos.z))
            return false;
        for (float value : part.rotation)
            if (!std::isfinite(value)) return false;
        return true;
    };

    basepart::Data root{};
    bool oriented = basepart::read(instance::findFirstChild(character, "HumanoidRootPart"), root) && finite(root);
    visual::Vec3 lo{INFINITY, INFINITY, INFINITY}, hi{-INFINITY, -INFINITY, -INFINITY};

    auto headInst = rig::head(character);
    for (auto inst : instance::children(character)) {
        auto name = inst == headInst ? std::string("Head") : instance::name(inst);
        if (!rig::bodyPart(name, type))
            continue;
        basepart::Data part{};
        if (!basepart::read(inst, part) || !finite(part))
            continue;
        points[name] = part;

        for (int i = 0; i < 8; i++) {
            auto pos = basepart::world(part, {part.size.x * ((i & 1) ? 0.5f : -0.5f), part.size.y * ((i & 2) ? 0.5f : -0.5f), part.size.z * ((i & 4) ? 0.5f : -0.5f)});
            if (oriented)
                pos = basepart::local(root, pos);
            lo.x = std::min(lo.x, pos.x);
            lo.y = std::min(lo.y, pos.y);
            lo.z = std::min(lo.z, pos.z);
            hi.x = std::max(hi.x, pos.x);
            hi.y = std::max(hi.y, pos.y);
            hi.z = std::max(hi.z, pos.z);
        }
    }

    if (std::isfinite(lo.x) && std::isfinite(hi.x)) {
        out.box3d = false;
        out.box3dWorld = true;
        for (int i = 0; i < 8; i++) {
            visual::Vec3 pos{(i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z};
            if (oriented)
                pos = basepart::world(root, pos);
            out.corners3[i] = pos;
            if (visual::project(state, pos, out.corners[i]))
                out.box3d = true;
            else
                out.corners[i] = {NAN, NAN};
        }
    }

    auto head = points.find("Head");
    if (head != points.end()) {
        const auto& size = head->second.size;
        out.head3 = head->second.pos;
        out.headSize3 = std::min({size.x, size.y, size.z}) * 0.5f;
        out.headWorld = true;
        projectHead(state, out);
    }

    auto line = [&](visual::Vec3 a, visual::Vec3 b) {
        out.bones3.emplace_back(a, b);
        visual::Vec2 p{}, q{};
        if (visual::project(state, a, p) && visual::project(state, b, q))
            out.bones.emplace_back(p, q);
    };

    auto get = [&](const char* name, visual::Vec3& pos) {
        auto part = points.find(name);
        if (part == points.end())
            return false;
        pos = part->second.pos;
        return true;
    };

    auto end = [](const basepart::Data& part, float y) { return basepart::world(part, {0, part.size.y * y, 0}); };

    if (type == rig::Type::R6) {
        auto torso = points.find("Torso");
        if (torso == points.end())
            return;
        auto upper = end(torso->second, 0.35f), lower = end(torso->second, -0.35f);
        line(upper, lower);

        for (const char* name : {"Left Arm", "Right Arm"}) {
            auto part = points.find(name);
            if (part == points.end())
                continue;
            auto shoulder = end(part->second, 0.35f);
            line(upper, shoulder);
            line(shoulder, end(part->second, -0.4f));
        }

        for (const char* name : {"Left Leg", "Right Leg"}) {
            auto part = points.find(name);
            if (part == points.end())
                continue;
            auto hip = end(part->second, 0.35f);
            line(lower, hip);
            line(hip, end(part->second, -0.4f));
        }
    } else {
        visual::Vec3 torso{}, hips{};
        if (!get("UpperTorso", torso) || !get("LowerTorso", hips))
            return;
        line(torso, hips);

        for (int i = 0; i < 4; i++) {
            auto parts = rig::chain(i);
            visual::Vec3 a{}, b{}, c{};
            if (!get(parts[0], a))
                continue;
            line(i < 2 ? torso : hips, a);
            if (get(parts[1], b)) {
                line(a, b);
                if (get(parts[2], c))
                    line(b, c);
            }
        }
    }
}

// this is the normal moving box for reference
static bool animatedBox(uintptr_t character, rig::Type rigType, const visual::State& state, Rect& out, std::vector<visual::Vec3>* hull) {
    bool first = true;

    for (auto part : instance::children(character)) {
        if (!rig::bodyPart(instance::name(part), rigType))
            continue;

        basepart::Data data{};
        if (!basepart::read(part, data))
            continue;
        Rect box;
        if (!partBox(data, state, box))
            continue;
        addBox(out, box, first);
        if (hull)
            corners(data, *hull);
    }

    return !first;
}

static bool onScreen(uintptr_t character, const visual::State& state) {
    auto root = instance::findFirstChild(character, "HumanoidRootPart");
    auto primitive = memory::read<uptr>(root + Offsets::BasePart::Primitive);
    visual::Vec3 pos{};
    if (!memory::valid(primitive) || !memory::read(primitive + Offsets::Primitive::Position, &pos, sizeof(pos)))
        return true;
    if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z))
        return true;

    const auto* m = state.matrix;
    float x = m[0] * pos.x + m[1] * pos.y + m[2] * pos.z + m[3];
    float y = m[4] * pos.x + m[5] * pos.y + m[6] * pos.z + m[7];
    float w = m[12] * pos.x + m[13] * pos.y + m[14] * pos.z + m[15];
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w))
        return true;

    constexpr float radius = 32.0f;
    auto outside = [&](float value, int row, float sign) {
        float a = m[12] + sign * m[row];
        float b = m[13] + sign * m[row + 1];
        float c = m[14] + sign * m[row + 2];
        float margin = radius * std::sqrt(a * a + b * b + c * c);
        return std::isfinite(margin) && w + sign * value < -margin;
    };

    return !outside(x, 0, 1) && !outside(x, 0, -1) &&
        !outside(y, 4, 1) && !outside(y, 4, -1);
}

static Frame frame(uintptr_t inst, uintptr_t character, const visual::State& state) {
    Frame out;
    out.owner = character;
    if (!memory::valid(character)) {
        out.gone = true;
        return out;
    }

    auto humanoid = gov::humanoid(character);
    auto rigType = rig::infer(character, memory::valid(humanoid) ? humanoid : 0);
    if (rigType == rig::Type::Unknown)
        return out;

    out.name = instance::name(inst);
    out.width = state.width;
    out.height = state.height;

    const auto& cfg = config::current().esp;

    if (!memory::valid(humanoid)) {
        out.health = out.maxHealth = 100.0f; // bot without a humanoid: no health to read
    } else if (!memory::read(humanoid + Offsets::Humanoid::Health, &out.health, sizeof(out.health)) || !memory::read(humanoid + Offsets::Humanoid::MaxHealth, &out.maxHealth, sizeof(out.maxHealth)) || !std::isfinite(out.health) || !std::isfinite(out.maxHealth)) {
        return out;
    }
    if (out.health <= 0 || out.maxHealth <= 0) {
        out.gone = true;
        return out;
    }

    if (config::current().boolean("esp", "tracers")) {
        auto local = localplayer::get();
        auto torso = [&](uptr model, rig::Type type, visual::Vec3& pos) {
            basepart::Data part{};
            auto name = rig::part("Torso", type);
            if (!*name || !basepart::read(instance::findFirstChild(model, name), part)) return false;
            pos = part.pos;
            return true;
        };
        visual::Vec3 from{}, to{};
        if (local.character != character && memory::valid(local.character) && torso(local.character, rig::type(local.humanoid), from) && torso(character, rigType, to)) {
            out.tracerFrom = from;
            out.tracerTo = to;
            out.tracerWorld = true;
            out.hasTracer = tracerPoints(state, from, to, out.tracer);
        }
    }

    if (!onScreen(character, state))
        return out;

    bool gotBox = false;
    if (cfg.stabilizer)
        gotBox = stabilizer::box(inst, character, humanoid, rigType, state, out.box, &out.hull);
    // this uses the normal box until the stablized one is ready
    if (!gotBox) {
        out.hull.clear();
        gotBox = animatedBox(character, rigType, state, out.box, &out.hull);
    }
    if (!gotBox || !validBox(out.box, out.width, out.height)) {
        out.hull.clear();
        return out;
    }

    if (cfg.style == "3D_Box" || config::current().boolean("esp", "skeleton") || config::current().boolean("esp", "head_dot"))
        geometry(character, rigType, state, out);

    out.visible = true;
    return out;
}

static Frame playerFrame(uintptr_t player, const visual::State& state) {
    if (!memory::valid(player))
        return {};

    auto character = gov::character(player);
    auto out = frame(player, character, state);
    if (gov::character(player) != character) {
        Frame respawned;
        respawned.gone = true;
        return respawned;
    }
    if (out.visible || out.hasTracer)
        teams::color(player, out.color);
    return out;
}

static bool inRange(uptr inst, const visual::Vec3& pos, float maxDist) {
    if (maxDist <= 0)
        return true;
    if (!memory::valid(inst))
        return false;

    auto root = instance::findFirstChild(inst, "HumanoidRootPart");
    if (!memory::valid(root))
        return false;

    auto prim = memory::read<uptr>(root + Offsets::BasePart::Primitive);
    visual::Vec3 partPos{};
    if (!memory::valid(prim) || !memory::read(prim + Offsets::Primitive::Position, &partPos, sizeof(partPos)))
        return false;

    if (!std::isfinite(partPos.x) || !std::isfinite(partPos.y) || !std::isfinite(partPos.z))
        return false;

    float x = partPos.x - pos.x;
    float y = partPos.y - pos.y;
    float z = partPos.z - pos.z;
    return x * x + y * y + z * z <= maxDist * maxDist;
}

// visible check: green when the camera sees the head or the root part, red behind walls.
// the result is cached for a short moment per character (ray tests against every wall)
namespace {
struct Seen {
    bool visible;
    std::chrono::steady_clock::time_point at;
};
thread_local std::unordered_map<uptr, Seen> seen;
}

static void visibilityColor(uptr character, const visual::Vec3& eye, Frame& frame, std::chrono::steady_clock::time_point now) {
    bool visible = false;
    auto it = seen.find(character);
    if (it != seen.end() && now - it->second.at < std::chrono::milliseconds(80)) {
        visible = it->second.visible;
    } else {
        for (auto inst : {rig::head(character), instance::findFirstChild(character, "HumanoidRootPart")}) {
            basepart::Data part{};
            if (basepart::read(inst, part) && std::isfinite(part.pos.x) && wallcheck::visible(eye, part.pos)) {
                visible = true;
                break;
            }
        }
        if (seen.size() > 512)
            seen.clear();
        seen[character] = {visible, now};
    }
    static constexpr float green[3] = {0.20f, 0.86f, 0.38f};
    static constexpr float red[3] = {0.96f, 0.26f, 0.26f};
    std::copy(visible ? green : red, (visible ? green : red) + 3, frame.color);
}

// keep the last good frame briefly when a read fails (same character, still alive)
namespace {
struct Held {
    Frame frame;
    std::chrono::steady_clock::time_point at;
};
constexpr auto holdFor = std::chrono::milliseconds(150);
thread_local std::unordered_map<uptr, Held> held;
thread_local uint64_t heldEpoch = 0;
}

static bool keep(uptr key, Frame& frame, std::chrono::steady_clock::time_point now) {
    if (frame.visible || frame.hasTracer) {
        held[key] = {frame, now};
        return true;
    }
    auto it = held.find(key);
    if (it == held.end())
        return false;
    if (frame.gone || now - it->second.at > holdFor || (frame.owner && it->second.frame.owner != frame.owner)) {
        held.erase(it);
        return false;
    }
    frame = it->second.frame;
    return true;
}

std::vector<Frame> frames(uptr base) {
    std::vector<Frame> out;
    auto now = std::chrono::steady_clock::now();
    if (auto* client = api::current(); client && heldEpoch != client->epoch) {
        held.clear();
        heldEpoch = client->epoch;
    }
    for (auto it = held.begin(); it != held.end();) {
        if (now - it->second.at > std::chrono::seconds(1))
            it = held.erase(it);
        else
            ++it;
    }
    auto players = gov::players();
    std::vector<uptr> instances;

    const auto& cfg = config::current().esp;
    if (!cfg.stabilizer)
        stabilizer::clear();

    visual::State state{};
    if (!visual::state(base, state))
        return out;
    bool friendcheck = cfg.friendcheck;
    bool allowLocal = cfg.allowLocalplayer;
    bool allowTeam = cfg.allowLocalplayerTeam;
    bool humanoidsOn = cfg.humanoids;

    auto lp = localplayer::get();
    auto local = lp.player;
    visual::Vec3 pos{};
    bool gotPos = memory::valid(lp.primitive) && memory::read(lp.primitive + Offsets::Primitive::Position, &pos, sizeof(pos)) && std::isfinite(pos.x) && std::isfinite(pos.y) && std::isfinite(pos.z);
    float maxDist = cfg.distanceLimitMax;
    if (maxDist > 0 && !gotPos)
        return out;

    visual::Vec3 eye{};
    bool visibleCheck = config::current().boolean("esp", "visible_check") && wallcheck::ready() && memory::valid(lp.cam) &&
                        memory::read(lp.cam + Offsets::Camera::CFrame + 9 * sizeof(float), &eye, sizeof(eye)) && std::isfinite(eye.x);

    for (auto player : players) {
        if (checks::skip(player, local, config::current().whitelist.esp, friendcheck))
            continue;

        if (player == local) {
            if (!allowLocal)
                continue;
        } else if (!allowTeam && checks::sameTeam(player, local)) {
            continue;
        }
        auto inst = gov::character(player);
        if (!inRange(inst, pos, maxDist))
            continue;

        auto frame = playerFrame(player, state);
        if (visibleCheck && frame.visible)
            visibilityColor(inst, eye, frame, now);
        if (keep(player, frame, now)) {
            instances.push_back(player);
            out.push_back(std::move(frame));
        }
    }

    std::vector<humanoids::Model> npcs;
    if (humanoidsOn)
        npcs = humanoids::models();
    if (config::current().boolean("esp", "bots")) {
        auto bots = humanoids::bots();
        npcs.insert(npcs.end(), bots.begin(), bots.end());
    }
    {
        for (const auto& model : npcs) {
            if (!inRange(model.inst, pos, maxDist))
                continue;

            auto current = frame(model.inst, model.inst, state);
            if (visibleCheck && current.visible)
                visibilityColor(model.inst, eye, current, now);
            if (keep(model.inst, current, now)) {
                instances.push_back(model.inst);
                out.push_back(std::move(current));
            }
        }
    }

    if (cfg.stabilizer)
        stabilizer::clean(instances);

    return out;
}

}
