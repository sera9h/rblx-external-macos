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
        bool bots = config::current().boolean("esp", "bots");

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
                if (type != rig::Type::Unknown) {
                    found.push_back({inst, humanoid, type});
                } else if (!humanoid && bots) {
                    // bot without a humanoid: needs a head, a root part and a torso to count as a character
                    bool head = false, root = false, r6 = false, r15 = false;
                    for (auto child : children) {
                        auto name = instance::name(child);
                        head = head || name == "Head";
                        root = root || name == "HumanoidRootPart";
                        r6 = r6 || name == "Torso";
                        r15 = r15 || name == "UpperTorso";
                    }
                    if (head && root && (r6 || r15))
                        found.push_back({inst, 0, r15 ? rig::Type::R15 : rig::Type::R6});
                }
            }

            pending.insert(pending.end(), children.begin(), children.end());

            if (++count % 32 == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }

        players = playerModels();
        std::erase_if(found, [&](const Model& model) { return players.count(model.inst); });

        {
            std::lock_guard<std::mutex> hold(cache->lock);
            if (handle == std::atomic_load(&client->handle) && game == gov::game(memory::base()))
                cache->saved = std::move(found);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    }
}

static std::vector<Model> saved(bool withHumanoid) {
    auto client = api::current();
    auto* cache = &client->npcs;
    std::call_once(cache->once, [client] { std::thread(scan, client).detach(); });
    std::lock_guard hold(cache->lock);
    std::vector<Model> out;
    for (const auto& model : cache->saved) {
        if ((model.humanoid != 0) == withHumanoid)
            out.push_back(model);
    }
    return out;
}

std::vector<Model> models() {
    return saved(true);
}

std::vector<Model> bots() {
    return saved(false);
}

}
