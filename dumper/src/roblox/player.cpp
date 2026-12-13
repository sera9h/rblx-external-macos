#include "dm.hpp"
#include <cmath>
#include <array>
#include <string>

namespace player {

static uptr mouse(uptr player) {
    std::array<uptr, 0x2000 / sizeof(uptr)> data{};

    if (!memory::read(player, data.data(), sizeof(data)))
        dump::couldntFind();

    std::vector<uptr> found;

    for (size_t i = 0; i < data.size(); ++i) {
        if (memory::valid(data[i]) && instance::className(data[i]) == "PlayerMouse")
            found.push_back(i * sizeof(uptr));
    }

    return dump::one(found);
}

static uptr zoom(uptr player, float wanted, uptr other = 0) {
    auto found = dump::matches(player, &wanted, sizeof(wanted), 0x1000);
    if (found.empty()) {
        for (uptr off = 0; off + sizeof(float) <= 0x1000; off += 4) {
            float got = 0;
            if (memory::read(player + off, &got, sizeof(got)) && std::isfinite(got) && std::abs(got - wanted) <= 0.001f)
                found.push_back(off);
        }
    }

    if (found.size() > 1 && other) {
        std::vector<uptr> near;
        for (auto off : found) {
            if (off + 4 == other || other + 4 == off)
                near.push_back(off);
        }
        if (near.size() == 1)
            return near.front();
    }

    return dump::one(found);
}

static std::string marker(uptr workspace, const std::string& name) {
    auto folder = instance::findFirstChild(workspace, name);
    auto child = dump::one(instance::children(folder));
    return instance::name(child);
}

static uptr locale(uptr player) {
    std::vector<uptr> found;
    for (uptr off = 0; off < 0x200; off += sizeof(uptr)) {
        auto value = memory::readString(player + off);
        if (value.size() == 2 && value[0] >= 'A' && value[0] <= 'Z' && value[1] >= 'A' && value[1] <= 'Z')
            found.push_back(off);
    }

    return dump::one(found);
}

uptr scan() {
    auto service = services::PlayerService();
    auto workspace = services::WorkspaceService();
    auto userId = std::stoll(marker(workspace, "UserID"));

    std::vector<uptr> players;

    for (auto inst : instance::children(service)) {
        if (instance::className(inst) == "Player" && !dump::matches(inst, &userId, sizeof(userId), 0x200, 4).empty())
            players.push_back(inst);
    }

    auto localPlayer = dump::one(players);
    auto team = instance::walk("game.Teams.Meow");
    auto character = instance::findFirstChild(workspace, instance::name(localPlayer));
    auto humanoid = instance::findFirstChild(character, "Humanoid");

    auto parent = memory::read<uptr>(humanoid + dump::get("Instance::Parent"));
    if (parent != character || instance::className(parent) != "Model")
        dump::couldntFind();

    auto minZoom = zoom(localPlayer, 0.528f);
    auto maxZoom = zoom(localPlayer, 128.0f, minZoom);
    auto accountAge = std::stoi(marker(workspace, "AccountAge"));
    auto displayName = marker(workspace, "DisplayName");

    auto localOffset = dump::pointer(service, localPlayer, 0x1800);
    auto age = dump::number(localPlayer, accountAge);
    auto display = dump::string(localPlayer, displayName, 0x200);
    auto healthDistance = dump::number(localPlayer, 132.233f);
    auto localeOffset = locale(localPlayer);
    auto teamOffset = dump::pointer(localPlayer, team, 0x1800);
    auto teamColor = dump::number(localPlayer, 1015);
    auto teamBrickColor = dump::number(team, 1015);
    auto model = dump::pointer(localPlayer, character, 0x1800);
    auto mouseOffset = mouse(localPlayer);
    auto nameDistance = dump::number(localPlayer, 342.853f);
    auto userOffset = dump::one(dump::matches(localPlayer, &userId, sizeof(userId), 0x200, 4));

    dump::add("Player::LocalPlayer", localOffset);
    dump::add("Player::AccountAge", age);
    dump::add("Player::CameraMode", minZoom + sizeof(float));
    dump::add("Player::DisplayName", display);
    dump::add("Player::HealthDisplayDistance", healthDistance);
    dump::add("Player::LocaleId", localeOffset);
    dump::add("Player::Team", teamOffset);
    dump::add("Player::TeamColor", teamColor);
    dump::add("Team::BrickColor", teamBrickColor);
    dump::add("Player::ModelInstance", model);
    dump::add("Player::Mouse", mouseOffset);
    dump::add("Player::MaxZoomDistance", maxZoom);
    dump::add("Player::MinZoomDistance", minZoom);
    dump::add("Player::NameDisplayDistance", nameDistance);
    dump::add("Player::UserId", userOffset);

    return humanoid;
}

}
