#include "dm.hpp"
#include <cstdlib>
#include <map>

namespace teams {

static const std::map<int, const char*> colors = {
    {1, "#f2f3f3"}, // White
    {2, "#a1a5a2"}, // Grey
    {3, "#f9e999"}, // Light yellow
    {5, "#d7c59a"}, // Brick yellow
    {6, "#c2dab8"}, // Light green (Mint)
    {9, "#e8bac8"}, // Light reddish violet
    {11, "#80bbdb"}, // Pastel Blue
    {21, "#c4281c"}, // Bright red
    {23, "#0d69ac"}, // Bright blue
    {24, "#f5cd30"}, // Bright yellow
    {26, "#1b2a35"}, // Black
    {37, "#4b974b"}, // Bright green
    {45, "#b4d2e4"}, // Light blue
    {104, "#6b327c"}, // Bright violet
    {105, "#e29b40"}, // Br. yellowish orange
    {106, "#da8541"}, // Bright orange
    {107, "#008f9c"}, // Bright bluish green
    {110, "#435493"}, // Bright bluish violet
    {119, "#a4bd47"}, // Br. yellowish green
    {123, "#d36f4c"}, // Br. reddish orange
    {124, "#923978"}, // Bright reddish violet
    {194, "#a3a2a5"}, // Medium stone grey
    {198, "#8e4285"}, // Bright reddish lilac
    {199, "#635f62"}, // Dark stone grey
    {208, "#e5e4df"}, // Light stone grey
    {221, "#cd6298"}, // Bright purple
    {1001, "#f8f8f8"}, // Institutional white
    {1002, "#cdcdcd"}, // Mid gray
    {1003, "#111111"}, // Really black
    {1004, "#ff0000"}, // Really red
    {1005, "#ffb000"}, // Deep orange
    {1009, "#ffff00"}, // New Yeller
    {1010, "#0000ff"}, // Really blue
};

bool color(uintptr_t player, float* out) {
    int32_t id = 0;
    if (!memory::read(player + Offsets::Player::TeamColor, &id, sizeof(id)) || id <= 0)
        return false;

    auto found = colors.find(id);
    auto hex = found == colors.end() ? "#a3a2a5" : found->second;
    auto value = std::strtoul(hex + 1, nullptr, 16);

    out[0] = ((value >> 16) & 0xff) / 255.0f;
    out[1] = ((value >> 8) & 0xff) / 255.0f;
    out[2] = (value & 0xff) / 255.0f;
    return true;
}

}
