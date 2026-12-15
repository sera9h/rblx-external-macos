#include "dm.hpp"

extern "C" int start(void* rbx);

// overlay worker thread: builds the frames, swapped in under framesLock

static bool computeShowOverlay() {
    bool menu = false;
    return (localplayer::menuIsOpened(menu) && !menu && features::on(features::Name::Esp) && !config::current().chams.enabled) || config::current().fovcircle.enabled || config::current().radar.enabled;
}

extern "C" bool updateOverlay(uintptr_t base) {
    auto* client = api::current();
    if (!client)
        return false;

    if (client->posesEpoch != client->epoch) {
        client->poses.clear();
        client->posesEpoch = client->epoch;
    }

    bool show = computeShowOverlay();
    client->overlayVisible = show;
    if (!show) {
        std::lock_guard hold(client->framesLock);
        client->frames.frames.clear();
        return false;
    }

    esp::Frames next;
    bool menu = false;
    bool open = localplayer::menuIsOpened(menu) && !menu;
    if (open && features::on(features::Name::Esp) && !config::current().chams.enabled)
        next.frames = esp::frames(base);

    if (config::current().radar.enabled) {
        auto snap = radar::update(base);
        std::lock_guard hold(client->radarLock);
        client->radar = std::move(snap);
    } else {
        std::lock_guard hold(client->radarLock);
        client->radar = {};
    }

    if (!next.frames.empty()) {
        next.width = next.frames[0].width;
        next.height = next.frames[0].height;
    } else {
        visual::State state{};
        if (config::current().fovcircle.enabled || config::current().radar.enabled)
            visual::state(base, state);
        next.width = state.width;
        next.height = state.height;
    }

    std::lock_guard hold(client->framesLock);
    client->frames = std::move(next);
    return true;
}

extern "C" float frameWidth(void) {
    auto* client = api::current();
    if (!client)
        return 0.f;
    std::lock_guard hold(client->framesLock);
    return client->frames.width;
}

extern "C" float frameHeight(void) {
    auto* client = api::current();
    if (!client)
        return 0.f;
    std::lock_guard hold(client->framesLock);
    return client->frames.height;
}

extern "C" bool useRbx(void* rbx) {
    api::bind(static_cast<api::Client*>(rbx));
    return api::ready();
}

extern "C" pid_t rbxPid() { return memory::machPid(); }
extern "C" uintptr_t rbxBase() { return memory::base(); }

extern "C" bool streamerMode() {
    return config::current().boolean("streamer", "enabled");
}

extern "C" bool showOverlay() {
    auto* client = api::current();
    return client && client->overlayVisible;
}

extern "C" bool rbxOverlayVisible(void* rbx) {
    auto* client = static_cast<api::Client*>(rbx);
    return client && client->overlayVisible;
}

namespace overlay {

int run(bool) {
    return start(api::current());
}

}
