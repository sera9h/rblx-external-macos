#include "dm.hpp"
#include <chrono>
#include <cmath>

namespace localplayer {

uptr camera() {
    auto workspace = services::WorkspaceService();
    return memory::valid(workspace) ? memory::read<uptr>(workspace + Offsets::Workspace::CurrentCamera) : 0;
}

Data get() {
    auto* client = api::current();
    auto& cache = client->player;
    std::lock_guard hold(cache.lock);

    auto game = client->game.load();
    if (!game || gov::game(memory::base()) != game)
        return {};

    auto now = std::chrono::steady_clock::now();
    if (now < cache.next && memory::valid(cache.data.primitive) && memory::valid(cache.data.cam))
        return cache.data;

    auto players = services::PlayerService();
    Data data{};
    data.player = memory::read<uptr>(players + Offsets::Player::LocalPlayer);
    data.character = gov::character(data.player);
    if (data.character == cache.data.character) {
        data.humanoid = cache.data.humanoid;
        data.hrp = cache.data.hrp;
    }
    if (!memory::valid(data.humanoid) || instance::parent(data.humanoid) != data.character)
        data.humanoid = gov::humanoid(data.character);
    if (!memory::valid(data.hrp) || instance::parent(data.hrp) != data.character)
        data.hrp = instance::findFirstChild(data.character, "HumanoidRootPart");
    data.primitive = memory::read<uptr>(data.hrp + Offsets::BasePart::Primitive);
    data.cam = camera();
    data.gui = cache.data.gui;
    data.uis = cache.data.uis;
    if (!memory::valid(data.gui))
        data.gui = instance::findFirstChildOfClass("game.GuiService");
    if (!memory::valid(data.uis))
        data.uis = instance::findFirstChildOfClass("game.UserInputService");

    cache.data = data;
    cache.next = now + std::chrono::milliseconds(250);
    return data;
}

bool zoom(float& distance) {
    auto player = get();
    if (!memory::valid(player.humanoid) || !memory::valid(player.cam))
        return false;

    basepart::Data root{};
    visual::Vec3 offset{}, camera{};
    if (!basepart::read(player.hrp, root) ||
        !memory::read(player.humanoid + Offsets::Humanoid::CameraOffset, &offset, sizeof(offset)) ||
        !memory::read(player.cam + Offsets::Camera::CFrame + 9 * sizeof(float), &camera, sizeof(camera)))
        return false;

    auto focus = basepart::world(root, {offset.x, offset.y + 1.5f, offset.z});
    float value = std::hypot(camera.x - focus.x, camera.y - focus.y, camera.z - focus.z);
    if (!std::isfinite(value))
        return false;

    distance = value;
    return true;
}

bool menuIsOpened(bool& open) {
    auto service = get().gui;
    return memory::valid(service) && memory::read(service + Offsets::GuiService::MenuIsOpen, &open, sizeof(open));
}

bool textboxIsFocused(bool& focused) {
    auto service = get().uis;
    uptr state = 0;
    uptr box = 0;
    if (!memory::valid(service) ||
        !memory::read(service + Offsets::UserInputService::WindowInputState, &state, sizeof(state)) ||
        !memory::valid(state) ||
        !memory::read(state + Offsets::WindowInputState::CurrentTextBox, &box, sizeof(box)))
        return false;

    focused = box != 0;
    return true;
}

bool mouseHit(const Data& player, visual::Vec3& point) {
    tasks::Frame frame;

    if (!tasks::hit(player, 0, false, frame))
        return false;

    point = {frame.value[9], frame.value[10], frame.value[11]};

    return true;
}

bool teleport(const Data& player, float height) {
    tasks::Frame frame;

    return tasks::hit(player, height, true, frame);
}

bool moveTo(const Data& player, const float* frame) {
    if (!memory::valid(player.primitive))
        return false;

    for (int i = 0; i < 12; ++i) {
        if (!std::isfinite(frame[i]))
            return false;
    }

    return memory::write(player.primitive + Offsets::Primitive::CFrame, frame, 12 * sizeof(float)) &&
        memory::write(player.primitive + Offsets::Primitive::AssemblyLinearVelocity, visual::Vec3{}) &&
        memory::write(player.primitive + Offsets::Primitive::AssemblyAngularVelocity, visual::Vec3{});
}

}
