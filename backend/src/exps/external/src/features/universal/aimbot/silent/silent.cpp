#include "dm.hpp"
#include <cmath>

namespace aimbot {

static thread_local Silent saved;

static_assert(sizeof(Ray) == 64);
static_assert(offsetof(Ray, active) == 8);
static_assert(offsetof(Ray, on) == 16);
static_assert(offsetof(Ray, seq) == 20);
static_assert(offsetof(Ray, point) == 24);
static_assert(offsetof(Ray, origin) == 40);
static_assert(offsetof(Ray, radius) == 52);
static_assert(offsetof(Ray, hits) == 56);

bool silent() {
    return config::current().aimbot.mode == "Silent" || games::flingthingsandpeople::silent();
}

static bool install() {
    auto slot = memory::base() + Offsets::WorldRoot::RaycastBoundDesc + Offsets::WorldRoot::FunctionPointerOffset;
    auto fn = memory::base() + Offsets::WorldRoot::RaycastFn;
    std::vector<uint8_t> code;
    if (!(memory::isX86() ? codeX86(code) : codeArm(code)))
        return false;

    Ray ray;
    ray.fn = fn;
    auto epoch = api::current()->epoch.load();
    if (!memory::hooks::install(saved.hook, slot, fn, std::move(code), 0x000000004e454559, &ray, sizeof(ray)))
        return false;

    saved.epoch = epoch;
    return true;
}

void silentPause() {
    if (auto* client = api::current())
        client->silentTarget = 0;
    if (saved.hook.block) {
        uint32_t on = 0;
        memory::hooks::write(saved.hook, saved.hook.block + memory::hooks::page + offsetof(Ray, on), &on, sizeof(on));
    }
}

bool silentReset() {
    silentPause();
    if (!memory::hooks::remove(saved.hook, offsetof(Ray, active)))
        return false;

    saved = {};
    return true;
}

bool silentMode(uptr base, uptr& target) {
    if (saved.hook.block &&
        (saved.hook.task != memory::machTask() || saved.epoch != api::current()->epoch) &&
        !silentReset()) {
        silentPause();
        return false;
    }

    if (saved.hook.block) {
        uptr current = 0;
        if (!memory::read(saved.hook.task, saved.hook.slot, &current, sizeof(current)) || current != saved.hook.block) {
            silentReset();
            return false;
        }
    }

    visual::State state{};
    visual::Vec3 point{};

    bool grab = games::flingthingsandpeople::silent();
    if (!visual::state(base, state) || (grab ? !games::flingthingsandpeople::features::aimbot::pick(target, point) : !pick(target, state, {state.width * 0.5f, state.height * 0.5f}, point))) {
        silentPause();
        return false;
    }

    auto camera = localplayer::get().cam;
    visual::Vec3 origin{};

    if (!memory::valid(camera) ||
        !memory::read(camera + Offsets::Camera::CFrame + 9 * sizeof(float), &origin, sizeof(origin)) ||
        !std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(origin.z) ||
        !std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z) ||
        !input::focused()) {
        silentPause();
        return false;
    }

    if (!saved.hook.block && !install()) {
        silentPause();
        return false;
    }

    auto data = saved.hook.block + memory::hooks::page;
    uint32_t seq = saved.seq + 1;
    uint32_t on = 1;
    if (!memory::hooks::write(saved.hook, data + offsetof(Ray, seq), &seq, sizeof(seq)) ||
        !memory::hooks::write(saved.hook, data + offsetof(Ray, point), &point, sizeof(point)) ||
        !memory::hooks::write(saved.hook, data + offsetof(Ray, origin), &origin, sizeof(origin)) ||
        !memory::hooks::write(saved.hook, data + offsetof(Ray, on), &on, sizeof(on))) {
        silentReset();
        return false;
    }

    saved.seq += 2;
    if (!memory::hooks::write(saved.hook, data + offsetof(Ray, seq), &saved.seq, sizeof(saved.seq))) {
        silentReset();
        return false;
    }

    if (saved.epoch != api::current()->epoch || !input::focused()) {
        silentPause();
        return false;
    }

    api::current()->silentTarget = target;
    return true;
}

}
