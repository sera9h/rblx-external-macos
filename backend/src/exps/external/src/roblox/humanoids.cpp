#include "dm.hpp"
#include <chrono>
#include <algorithm>
#include <thread>
#include <unordered_set>

// we use this to find npcs in the game which 98% of npcs have humanoids in them

namespace humanoids {

static std::unordered_set<uptr> playerModels() {
    std::unordered_set<uptr> out;
    for (auto player : gov::players())
        out.insert(gov::character(player));
    return out;
}

static void scan(api::Client* client) {
    auto* cache = &client->npcs;
    api::bind(client);
    while (true) {
        if (!api::ready()) {
            {
                std::lock_guard<std::mutex> hold(cache->lock);
                cache->saved.clear();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }
        auto handle = std::atomic_load(&client->handle);
        auto game = gov::game(memory::base());
        std::vector<Model> found;
        std::vector<uptr> pending{services::WorkspaceService()};
        std::unordered_set<uptr> seen;
        auto players = playerModels();
        size_t count = 0;
        // apocalypse rising: zombies live in Workspace.Zombies without a humanoid
        bool apoc = config::current().text("gamemode", "selected") == "apocalypserising";
        uptr zombies = apoc ? instance::findFirstChild(services::WorkspaceService(), "Zombies") : 0;

        while (!pending.empty()) {
            auto inst = pending.back();
            pending.pop_back();
            if (!memory::valid(inst) || !seen.insert(inst).second)
                continue;

            auto children = instance::children(inst);
            if (!players.count(inst) && instance::className(inst) == "Model") { // character model
                uptr humanoid = 0;
                for (auto child : children) {
                    if (instance::className(child) == "Humanoid") {
                        humanoid = child;
                        break;
                    }
                }
                auto type = rig::type(humanoid);
                if (type == rig::Type::Unknown && !humanoid && memory::valid(zombies) && instance::parent(inst) == zombies)
                    type = rig::infer(inst, 0);
                if (type != rig::Type::Unknown)
                    found.push_back({inst, humanoid, type});
            }

            pending.insert(pending.end(), children.begin(), children.end());

            if (++count % 32 == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }

        players = playerModels();
        std::erase_if(found, [&](const Model& model) { return players.count(model.inst); });

        // our own character isn't linked to us in apocalypse rising: it's the one right at the camera
        if (apoc && !memory::valid(localplayer::get().character)) {
            visual::Vec3 eye{};
            auto cam = localplayer::camera();
            if (memory::valid(cam) && memory::read(cam + Offsets::Camera::CFrame + 9 * sizeof(float), &eye, sizeof(eye))) {
                float best = 15.0f * 15.0f;
                uptr own = 0;
                for (const auto& model : found) {
                    basepart::Data root{};
                    if (!model.humanoid || !basepart::read(instance::findFirstChild(model.inst, "HumanoidRootPart"), root))
                        continue;
                    float dx = root.pos.x - eye.x, dy = root.pos.y - eye.y, dz = root.pos.z - eye.z;
                    float d = dx * dx + dy * dy + dz * dz;
                    if (d < best) {
                        best = d;
                        own = model.inst;
                    }
                }
                std::erase_if(found, [&](const Model& model) { return model.inst == own; });
            }
        }

        {
            std::lock_guard<std::mutex> hold(cache->lock);
            if (handle == std::atomic_load(&client->handle) && game == gov::game(memory::base()))
                cache->saved = std::move(found);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    }
}

std::vector<Model> models() {
    auto client = api::current();
    auto* cache = &client->npcs;
    std::call_once(cache->once, [client] { std::thread(scan, client).detach(); });
    std::lock_guard hold(cache->lock);
    return cache->saved;
}

}
