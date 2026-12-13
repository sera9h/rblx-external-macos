#include "dm.hpp"

namespace spectate {

static thread_local Saved saved;

static uintptr_t target(const std::string& username) {
    for (auto player : gov::players()) {
        if (instance::name(player) != username)
            continue;

        return gov::humanoid(gov::character(player));
    }

    return 0;
}

void run() {
    auto* client = api::current();
    auto game = client ? client->game.load() : 0;
    auto local = localplayer::get();
    auto camera = localplayer::camera();
    auto& settings = config::current().spectate;

    if (saved.game && (saved.game != game || saved.camera != camera))
        saved = {};

    if (!memory::valid(game) || !memory::valid(camera))
        return;

    uintptr_t subject = 0;
    if (!memory::read(camera + Offsets::Camera::CameraSubject, &subject, sizeof(subject)))
        return;

    bool enabled = settings.enabled && !settings.username.empty();
    if (saved.subject && (!enabled || saved.username != settings.username)) {
        auto restore = saved.humanoid ? local.humanoid : local.hrp;
        if (subject == saved.subject && memory::valid(restore))
            memory::write(camera + Offsets::Camera::CameraSubject, restore);

        saved = {};

        if (!enabled)
            return;

        subject = memory::read<uintptr_t>(camera + Offsets::Camera::CameraSubject);
    }

    if (!enabled)
        return;

    auto humanoid = target(settings.username);
    if (!memory::valid(humanoid)) {
        if (saved.subject && subject != saved.subject && subject != saved.original)
            saved = {};
        return;
    }

    if (saved.subject) {
        if (subject != saved.subject && subject != saved.original && subject != local.humanoid && subject != local.hrp) {
            saved = {};
            return;
        }

        if (humanoid != saved.subject && (subject == saved.subject || subject == saved.original || subject == local.humanoid || subject == local.hrp) && memory::write(camera + Offsets::Camera::CameraSubject, humanoid))
            saved.subject = humanoid;

        return;
    }

    saved.game = game;
    saved.camera = camera;
    saved.original = subject;
    saved.humanoid = subject == local.humanoid;
    saved.username = settings.username;

    if (memory::write(camera + Offsets::Camera::CameraSubject, humanoid))
        saved.subject = humanoid;
    else
        saved = {};
}

}
