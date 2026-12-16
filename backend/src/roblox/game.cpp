#include "dm.hpp"
#include <unordered_map>

namespace gov {

uptr game(uptr base) {
    // fake dm to real dm method
    // the other methods that I used for fdm2rdm in the past on mac were shitty

    auto fake = memory::read<uptr>(base + Offsets::FakeDataModel::Pointer);
    if (!memory::valid(fake))
        return 0;

    auto game = memory::read<uptr>(fake + Offsets::FakeDataModel::RealDataModel);
    return memory::valid(game) ? game : 0;
}

std::vector<uptr> players() {
    std::vector<uptr> out;
    auto service = services::PlayerService();
    if (!memory::valid(service))
        return out;

    for (auto player : instance::children(service)) {
        if (instance::className(player) == "Player")
            out.push_back(player);
    }

    return out;
}

// the workspace folder the selected game keeps its characters in, or none.
// add a game here (and in the launch picker) when it needs one.
static std::string characterFolder() {
    auto game = config::current().text("gamemode", "selected");
    if (game == "dropzone")
        return "Live"; // Workspace.Live.<username>
    return {};
}

// some games keep characters in a workspace folder without setting Player.Character.
// only used when the engine pointer is empty.
static uptr folderCharacter(uptr player) {
    using clock = std::chrono::steady_clock;
    struct Entry {
        uptr model = 0;
        clock::time_point checked{};
    };
    static std::mutex lock;
    static std::unordered_map<uptr, Entry> cache;

    auto now = clock::now();
    {
        std::lock_guard hold(lock);
        auto it = cache.find(player);
        if (it != cache.end() && now - it->second.checked < std::chrono::milliseconds(500))
            return it->second.model;
    }

    uptr model = 0;
    auto folder = characterFolder();
    auto workspace = services::WorkspaceService();
    auto name = instance::name(player);
    if (!folder.empty() && memory::valid(workspace) && !name.empty()) {
        auto holder = instance::findFirstChild(workspace, folder);
        auto found = memory::valid(holder) ? instance::findFirstChild(holder, name) : 0;
        if (memory::valid(found) && instance::className(found) == "Model")
            model = found;
    }

    std::lock_guard hold(lock);
    if (cache.size() > 512)
        cache.clear();
    cache[player] = {model, now};
    return model;
}

uptr character(uptr player) {
    if (!memory::valid(player))
        return 0;

    auto model = memory::read<uptr>(player + Offsets::Player::ModelInstance);
    if (memory::valid(model))
        return model;

    return folderCharacter(player);
}

uptr humanoid(uptr character) {
    if (!memory::valid(character))
        return 0;

    return instance::findFirstChildOfClass(character, "Humanoid");
}

}
