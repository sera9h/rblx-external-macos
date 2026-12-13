#include "dm.hpp"

namespace services {

uptr WorkspaceService() {
    return instance::findFirstChildOfClass("game.Workspace");
}

uptr LightingService() {
    return instance::findFirstChildOfClass("game.Lighting");
}

uptr PlayerService() {
    return instance::findFirstChildOfClass("game.Players");
}

uptr FriendService() {
    return instance::findFirstChildOfClass("game.FriendService");
}

uptr ReplicatedStorageService() {
    return instance::findFirstChildOfClass("game.ReplicatedStorage");
}

uptr TeamsService() {
    return instance::findFirstChildOfClass("game.Teams");
}

}
