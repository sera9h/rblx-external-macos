#include "dm.hpp"
#include <algorithm>
#include <chrono>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace hitboxexpander {

using uptr = uintptr_t;

static void restore(std::unordered_map<uptr, Saved>& saved) {
    for (const auto& [primitive, part] : saved)
        if (memory::read<uptr>(part.inst + Offsets::BasePart::Primitive) == primitive)
            memory::write(primitive + Offsets::Primitive::Size, part.base);

    saved.clear();
}

static void update(uptr character, float scale, std::unordered_map<uptr, Saved>& saved, std::unordered_set<uptr>& seen) {
    for (const char* name : {"HumanoidRootPart", "Torso", "Head"}) {
        auto inst = instance::findFirstChild(character, name);
        auto primitive = memory::read<uptr>(inst + Offsets::BasePart::Primitive);
        visual::Vec3 size{};

        if (!memory::valid(primitive) || !memory::read(primitive + Offsets::Primitive::Size, &size, sizeof(size)))
            continue;

        seen.insert(primitive);
        auto [it, fresh] = saved.try_emplace(primitive, Saved{inst, size, {}});
        auto& data = it->second;
        if (!fresh && (size.x != data.applied.x || size.y != data.applied.y || size.z != data.applied.z))
            data.base = size;

        auto wanted = data.base;
        wanted.x = std::min(wanted.x * scale, 50.0f);
        wanted.y = std::min(wanted.y * scale, 50.0f);
        wanted.z = std::min(wanted.z * scale, 50.0f);
        data.applied = wanted;

        if (size.x != wanted.x || size.y != wanted.y || size.z != wanted.z) {
            if (!memory::write(primitive + Offsets::Primitive::Size, wanted))
                data.applied = size;
        }
    }
}

int run(bool background) {
    std::unordered_map<uptr, Saved> saved;
    uint64_t epoch = 0;

    while (background && !api::stopping()) {
        if (epoch != api::current()->epoch) {
            saved.clear();
            epoch = api::current()->epoch;
        }

        if (!api::ready()) {
            saved.clear();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        auto settings = config::current().hitboxexpander;
        if (!settings.enabled || settings.size < 1.0f) {
            restore(saved);
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        auto local = localplayer::get();
        if (!memory::valid(local.player)) {
            restore(saved);
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        std::unordered_set<uptr> seen;
        for (auto player : gov::players()) {
            if (checks::skip(player, local.player, config::current().whitelist.hitboxexpander, settings.friendcheck))
                continue;
            if (player == local.player && !settings.allowLocalplayer)
                continue;
            if (player != local.player && !settings.allowLocalplayerTeam && checks::sameTeam(player, local.player))
                continue;
            auto character = gov::character(player);
            auto humanoid = gov::humanoid(character);
            if (memory::valid(character) && checks::alive(humanoid))
                update(character, settings.size, saved, seen);
        }

        if (settings.humanoids) {
            for (const auto& model : humanoids::models())
                if (memory::valid(model.inst) && checks::alive(model.humanoid))
                    update(model.inst, settings.size, saved, seen);
        }

        for (auto it = saved.begin(); it != saved.end();) {
            if (seen.contains(it->first)) {
                ++it;
                continue;
            }

            if (memory::read<uptr>(it->second.inst + Offsets::BasePart::Primitive) == it->first)
                memory::write(it->first + Offsets::Primitive::Size, it->second.base);
            it = saved.erase(it);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    restore(saved);
    return 0;
}

}
