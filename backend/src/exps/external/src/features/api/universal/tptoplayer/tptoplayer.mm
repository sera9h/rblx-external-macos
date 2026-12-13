#include "dm.hpp"

namespace api::universal::tptoplayer {

std::pair<int, std::string> request(const std::string& method, const std::string& path) {
    auto name = path.substr(sizeof("players/") - 1);
    auto slash = name.find('/');
    if (slash == std::string::npos || name.substr(slash + 1) != "teleport" || slash == 0)
        return {404, {}};

    if (method != "POST")
        return {405, {}};

    auto result = ::tptoplayer::set(name.substr(0, slash));
    if (result == ::tptoplayer::Result::Missing)
        return {404, {}};
    if (result == ::tptoplayer::Result::Unavailable)
        return {409, {}};
    if (result == ::tptoplayer::Result::Failed)
        return {500, {}};

    return {200, "{\"teleported\":true}"};
}

}
