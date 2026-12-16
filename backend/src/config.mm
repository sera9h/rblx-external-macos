#include "dm.hpp"
#import <Foundation/Foundation.h>
#include <charconv>
#include <cmath>
#include <limits>
#include <cctype>
#include <map>

namespace config {

static id object(const Data& data) {
    return (__bridge id)data.root.get();
}

static Data keep(id root) {
    Data data;
    data.root = std::shared_ptr<const void>(CFBridgingRetain(root), CFRelease);
    data.read();
    return data;
}

static id value(const Data& data, const char* group, const char* key) {
    @autoreleasepool {
        return object(data)[[NSString stringWithUTF8String:group]][[NSString stringWithUTF8String:key]];
    }
}

bool Data::boolean(const char* group, const char* key) const {
    return [value(*this, group, key) boolValue];
}

int Data::integer(const char* group, const char* key) const {
    return [value(*this, group, key) intValue];
}

float Data::number(const char* group, const char* key) const {
    return [value(*this, group, key) floatValue];
}

std::string Data::text(const char* group, const char* key) const {
    @autoreleasepool {
        return [value(*this, group, key) UTF8String] ?: "";
    }
}

std::vector<std::string> Data::strings(const char* group, const char* key) const {
    @autoreleasepool {
        std::vector<std::string> out;
        id list = value(*this, group, key);

        if (![list isKindOfClass:[NSArray class]])
            return out;

        for (id item in list) {
            if (![item isKindOfClass:[NSString class]])
                return {};

            out.emplace_back([item UTF8String]);
        }

        return out;
    }
}

static bool rangeValue(const std::string& text, Range& out) {
    auto dash = text.find('-');
    if (dash == std::string::npos) return false;
    auto a = std::from_chars(text.data(), text.data() + dash, out.min);
    auto b = std::from_chars(text.data() + dash + 1, text.data() + text.size(), out.max);
    return a.ec == std::errc{} && b.ec == std::errc{} && a.ptr == text.data() + dash &&
        b.ptr == text.data() + text.size() && out.min >= 0 && out.min <= out.max;
}

Range Data::range(const char* group, const char* field) const {
    Range out;
    rangeValue(text(group, field), out);
    return out;
}

static int lookup(std::string name) {
    for (char& c : name)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    static const std::map<std::string, int> names{
        {"a", 0},
        {"b", 11},
        {"c", 8},
        {"d", 2},
        {"e", 14},
        {"f", 3},
        {"g", 5},
        {"h", 4},
        {"i", 34},
        {"j", 38},
        {"k", 40},
        {"l", 37},
        {"m", 46},
        {"n", 45},
        {"o", 31},
        {"p", 35},
        {"q", 12},
        {"r", 15},
        {"s", 1},
        {"t", 17},
        {"u", 32},
        {"v", 9},
        {"w", 13},
        {"x", 7},
        {"y", 16},
        {"z", 6},
        {"0", 29},
        {"1", 18},
        {"2", 19},
        {"3", 20},
        {"4", 21},
        {"5", 23},
        {"6", 22},
        {"7", 26},
        {"8", 28},
        {"9", 25},
        {"f1", 122},
        {"f2", 120},
        {"f3", 99},
        {"f4", 118},
        {"f5", 96},
        {"f6", 97},
        {"f7", 98},
        {"f8", 100},
        {"f9", 101},
        {"f10", 109},
        {"f11", 103},
        {"f12", 111},
        {"f13", 105},
        {"f14", 107},
        {"f15", 113},
        {"f16", 106},
        {"f17", 64},
        {"f18", 79},
        {"f19", 80},
        {"f20", 90},
        {"shift", 56},
        {"control", 59},
        {"ctrl", 59},
        {"option", 58},
        {"alt", 58},
        {"command", 55},
        {"cmd", 55},
        {"space", 49},
        {"tab", 48},
        {"escape", 53},
        {"right shift", 60},
        {"right control", 62},
        {"right option", 61},
        {"right command", 54},
        {"caps lock", 57},
        {"fn", 63},
        {"enter", 36},
        {"return", 36},
        {"delete", 51},
        {"backspace", 51},
        {"-", 27},
        {"=", 24},
        {"[", 33},
        {"]", 30},
        {"\\", 42},
        {";", 41},
        {"'", 39},
        {",", 43},
        {".", 47},
        {"/", 44},
        {"`", 50},
        {"left", 123},
        {"right", 124},
        {"down", 125},
        {"up", 126},
        {"left mouse", 128},
        {"left click", 128},
        {"right mouse", 129},
        {"right click", 129},
        {"middle mouse", 130},
        {"middle click", 130},
        {"mouse 4", 131},
        {"mouse 5", 132}
    };

    auto it = names.find(name);
    return it == names.end() ? -1 : it->second;
}

static bool parse(id value, std::vector<int>& out, bool mouse) {
    if ([value isKindOfClass:[NSNumber class]]) {
        double n = [value doubleValue];
        if (!std::isfinite(n) || n != std::trunc(n) || n < -1 || n >= (mouse ? 32 : 128))
            return false;
        if (n >= 0)
            out.push_back(static_cast<int>(n) + (mouse ? 128 : 0));
        return true;
    }

    if (![value isKindOfClass:[NSString class]])
        return false;

    std::string text = [value UTF8String];
    if (text.empty())
        return true;
    size_t start = 0;
    while (start < text.size()) {
        auto end = text.find('+', start);
        auto part = text.substr(start, end == std::string::npos ? end : end - start);
        auto first = part.find_first_not_of(" \t\r\n");
        auto last = part.find_last_not_of(" \t\r\n");
        if (first == std::string::npos)
            return false;
        int code = lookup(part.substr(first, last - first + 1));
        if (code < 0)
            return false;
        out.push_back(code);
        if (end == std::string::npos)
            return true;
        start = end + 1;
    }
    return false;
}

static bool bindable(const std::string& group, const std::string& field) {
    return field == "toggle" || ((group == "aimbot" || group == "clicktp" || group == "desync") && field == "trigger") || (group == "fly" && (field == "forward" || field == "back" || field == "left" || field == "right" || field == "up" || field == "down"));
}

std::vector<int> Data::binding(const char* group, const char* field) const {
    std::vector<int> out;
    bool mouse = std::string(field) == "trigger";
    if (!parse(value(*this, group, field), out, mouse))
        out.clear();
    return out;
}

void Data::read() {
    whitelist.universal = boolean("whitelist", "universal");
    whitelist.players = strings("whitelist", "players");
    whitelist.aimbot = strings("whitelist", "aimbot");
    whitelist.esp = strings("whitelist", "esp");
    whitelist.hitboxexpander = strings("whitelist", "hitboxexpander");

    for (auto* list : {&whitelist.players, &whitelist.aimbot, &whitelist.esp, &whitelist.hitboxexpander}) {
        for (auto& name : *list)
            for (auto& c : name)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }

    esp.enabled = boolean("esp", "enabled");
    esp.style = text("esp", "style");
    esp.toggle = binding("esp", "toggle");
    esp.stabilizer = boolean("esp", "stabilizer");
    esp.smoothing = boolean("esp", "smoothing");
    esp.friendcheck = boolean("esp", "friendcheck");
    esp.allowLocalplayer = boolean("esp", "allow_localplayer");
    esp.allowLocalplayerTeam = boolean("esp", "allow_localplayer_team");
    esp.humanoids = boolean("esp", "humanoids");
    esp.playerName = boolean("esp", "player_name");
    esp.healthLabel = boolean("esp", "health_label");
    esp.healthBar = boolean("esp", "health_bar");
    esp.distanceLimitMax = number("esp", "distance_limit_max");

    aimbot.enabled = boolean("aimbot", "enabled");
    aimbot.toggle = binding("aimbot", "toggle");
    aimbot.trigger = binding("aimbot", "trigger");
    aimbot.alwaysOn = boolean("aimbot", "always_on");
    aimbot.mode = text("aimbot", "mode");
    aimbot.part = text("aimbot", "part");
    aimbot.closestTo = text("aimbot", "closest_to");
    aimbot.lockOn = boolean("aimbot", "lock_on");
    aimbot.smoothness = number("aimbot", "smoothness");
    aimbot.teamcheck = boolean("aimbot", "teamcheck");
    aimbot.friendcheck = boolean("aimbot", "friendcheck");
    aimbot.alivecheck = boolean("aimbot", "alivecheck");
    aimbot.wallcheck = boolean("aimbot", "wallcheck");
    aimbot.humanoids = boolean("aimbot", "humanoids");

    fovcircle.enabled = boolean("fovcircle", "enabled");
    fovcircle.fill = boolean("fovcircle", "fill");
    fovcircle.fillTransparency = number("fovcircle", "fill_transparency");
    fovcircle.radius = number("fovcircle", "radius");
    fovcircle.thickness = number("fovcircle", "thickness");
    fovcircle.color = text("fovcircle", "color");

    radar.enabled = boolean("radar", "enabled");
    radar.buildings = boolean("radar", "buildings");
    radar.players = boolean("radar", "players");
    radar.playerGlow = boolean("radar", "player_glow");
    radar.allowLocalplayerTeam = boolean("radar", "allow_localplayer_team");
    radar.setRoofOpacity = boolean("radar", "set_roof_opacity");
    radar.humanoids = boolean("radar", "humanoids");
    radar.size = number("radar", "size");
    radar.roofOpacity = std::clamp(number("radar", "roof_opacity"), 0.0f, 100.0f);

    triggerbot.enabled = boolean("triggerbot", "enabled");
    triggerbot.toggle = binding("triggerbot", "toggle");
    triggerbot.teamcheck = boolean("triggerbot", "teamcheck");
    triggerbot.friendcheck = boolean("triggerbot", "friendcheck");
    triggerbot.alivecheck = boolean("triggerbot", "alivecheck");
    triggerbot.wallcheck = boolean("triggerbot", "wallcheck");
    triggerbot.delay = integer("triggerbot", "delay");
    triggerbot.randomizedDelay = range("triggerbot", "randomized_delay_range");
    triggerbot.randomizedDelay.enabled = boolean("triggerbot", "randomized_delay");
    triggerbot.randomizedReactionTime = range("triggerbot", "randomized_reaction_time_range");
    triggerbot.randomizedReactionTime.enabled = boolean("triggerbot", "randomized_reaction_time");
    triggerbot.humanoids = boolean("triggerbot", "humanoids");

    fly.enabled = boolean("fly", "enabled");
    fly.toggle = binding("fly", "toggle");
    fly.speed = number("fly", "speed");
    fly.hover = number("fly", "hover");
    fly.forward = binding("fly", "forward");
    fly.left = binding("fly", "left");
    fly.back = binding("fly", "back");
    fly.right = binding("fly", "right");
    fly.up = binding("fly", "up");
    fly.down = binding("fly", "down");

    walkspeed.enabled = boolean("walkspeed", "enabled");
    walkspeed.speed = number("walkspeed", "speed");

    jumppower.enabled = boolean("jumppower", "enabled");
    jumppower.value = number("jumppower", "value");

    jumpheight.enabled = boolean("jumpheight", "enabled");
    jumpheight.value = number("jumpheight", "value");

    usejumppower.enabled = boolean("usejumppower", "enabled");
    usejumppower.value = boolean("usejumppower", "value");

    velocityspeed.enabled = boolean("velocityspeed", "enabled");
    velocityspeed.speed = number("velocityspeed", "speed");

    freecam.enabled = boolean("freecam", "enabled");
    freecam.toggle = binding("freecam", "toggle");
    freecam.speed = number("freecam", "speed");

    infjump.enabled = boolean("infjump", "enabled");
    infjump.toggle = binding("infjump", "toggle");

    clicktp.enabled = boolean("clicktp", "enabled");
    clicktp.toggle = binding("clicktp", "toggle");
    clicktp.trigger = binding("clicktp", "trigger");

    hitboxexpander.enabled = boolean("hitboxexpander", "enabled");
    hitboxexpander.size = number("hitboxexpander", "size");
    hitboxexpander.friendcheck = boolean("hitboxexpander", "friendcheck");
    hitboxexpander.humanoids = boolean("hitboxexpander", "humanoids");
    hitboxexpander.allowLocalplayer = boolean("hitboxexpander", "allow_localplayer");
    hitboxexpander.allowLocalplayerTeam = boolean("hitboxexpander", "allow_localplayer_team");

    gravity.enabled = boolean("gravity", "enabled");
    gravity.value = number("gravity", "value");

    fullbright.enabled = boolean("fullbright", "enabled");

    fov.enabled = boolean("fov", "enabled");
    fov.value = number("fov", "value");

    nofog.enabled = boolean("nofog", "enabled");
    unlockedcamerazoom.enabled = boolean("unlockedcamerazoom", "enabled");

    spectate.enabled = boolean("spectate", "enabled");
    spectate.username = text("spectate", "username");

    noclip.enabled = boolean("noclip", "enabled");
    noclip.toggle = binding("noclip", "toggle");

    desync.enabled = boolean("desync", "enabled");
    desync.trigger = binding("desync", "trigger");

    chams.enabled = esp.enabled && esp.style == "Engine_Chams";
    chams.style = text("chams", "style");
    auto color = text("chams", "color");
    const std::string colors[] = {"Red", "Green", "Yellow", "Blue", "Pink", "Cyan", "Normal"};
    chams.colorIndex = 1;
    for (int i = 0; i < 7; i++)
        if (color == colors[i]) chams.colorIndex = i;
    chams.friendcheck = boolean("chams", "friendcheck");
    chams.humanoids = boolean("chams", "humanoids");
    chams.allowLocalplayer = boolean("chams", "allow_localplayer");
    chams.allowLocalplayerTeam = boolean("chams", "allow_localplayer_team");
}

static bool boolean(id value) {
    return [value isKindOfClass:[NSNumber class]] && CFGetTypeID((__bridge CFTypeRef)value) == CFBooleanGetTypeID();
}

static void migrateColor(NSMutableDictionary* chams) {
    id old = chams[@"color_index"];
    NSArray* colors = @[@"Red", @"Green", @"Yellow", @"Blue", @"Pink", @"Cyan", @"Normal"];
    if (!chams[@"color"] && [old isKindOfClass:[NSNumber class]] && !boolean(old)) {
        NSInteger index = [old integerValue];
        if (index >= 0 && index < (NSInteger)colors.count) chams[@"color"] = colors[index];
    }
    [chams removeObjectForKey:@"color_index"];
}

std::vector<std::pair<std::string, std::vector<int>>> Data::toggles() const {
    @autoreleasepool {
        std::vector<std::pair<std::string, std::vector<int>>> out;

        for (NSString* name in object(*this)) {
            id code = object(*this)[name][@"toggle"];
            std::vector<int> codes;
            if (code && parse(code, codes, false) && !codes.empty())
                out.emplace_back(name.UTF8String, std::move(codes));
        }

        return out;
    }
}

Data parse(const std::string& text) {
    @autoreleasepool {
        NSData* bytes = [NSData dataWithBytes:text.data() length:text.size()];
        id root = [NSJSONSerialization JSONObjectWithData:bytes options:NSJSONReadingJSON5Allowed error:nil];
        if (![root isKindOfClass:[NSDictionary class]])
            return {};
        if ([root[@"chams"] isKindOfClass:[NSDictionary class]]) {
            NSMutableDictionary* updated = [root mutableCopy];
            NSMutableDictionary* chams = [root[@"chams"] mutableCopy];
            migrateColor(chams);
            [chams removeObjectsForKeys:@[@"solid_fill", @"solid_opacity", @"solid_color"]];
            [chams removeObjectForKey:@"mode"];
            BOOL oldOn = [chams[@"enabled"] boolValue];
            [chams removeObjectForKey:@"enabled"];
            updated[@"chams"] = chams;
            root = updated;
            if (![root[@"esp"] isKindOfClass:[NSDictionary class]]) oldOn = NO;
            if (oldOn) {
                NSMutableDictionary* esp = [root[@"esp"] mutableCopy];
                if (!esp[@"style"]) esp[@"style"] = @"Engine_Chams";
                NSMutableDictionary* next = [root mutableCopy];
                next[@"esp"] = esp;
                root = next;
            }
        }
        if ([root[@"esp"] isKindOfClass:[NSDictionary class]]) {
            NSMutableDictionary* cleanRoot = [root mutableCopy];
            NSMutableDictionary* esp = [root[@"esp"] mutableCopy];
            if (!esp[@"box"]) esp[@"box"] = @YES;
            if (!esp[@"skeleton"]) esp[@"skeleton"] = @NO;
            if (!esp[@"head_dot"]) esp[@"head_dot"] = @NO;
            if (!esp[@"visible_check"]) esp[@"visible_check"] = @NO;
            if (!esp[@"tracers"]) esp[@"tracers"] = @NO;
            id oldMode = esp[@"mode"];
            if (!esp[@"style"]) esp[@"style"] = [oldMode isEqualToString:@"Engine_Chams"] ? @"Engine_Chams" : @"2D_Box";
            if ([esp[@"style"] isKindOfClass:[NSString class]] && [esp[@"style"] isEqualToString:@"Camera"]) esp[@"style"] = @"2D_Camera";
            [esp removeObjectForKey:@"mode"];
            cleanRoot[@"esp"] = esp;
            root = cleanRoot;
        }
        id style = root[@"chams"][@"style"];
        if ([style isKindOfClass:[NSNumber class]] && !boolean(style)) {
            NSMutableDictionary* updated = [root mutableCopy];
            NSMutableDictionary* chams = [root[@"chams"] mutableCopy];
            chams[@"style"] = [style intValue] == 1 ? @"Wireframe" : @"Ghost";
            updated[@"chams"] = chams;
            root = updated;
        }
        if ([root[@"radar"] isKindOfClass:[NSDictionary class]] && !root[@"radar"][@"shape"]) {
            NSMutableDictionary* updated = [root mutableCopy];
            NSMutableDictionary* radar = [root[@"radar"] mutableCopy];
            radar[@"shape"] = @"Square";
            updated[@"radar"] = radar;
            root = updated;
        }
        if ([root[@"radar"] isKindOfClass:[NSDictionary class]]) {
            NSMutableDictionary* updated = [root mutableCopy];
            NSMutableDictionary* radar = [root[@"radar"] mutableCopy];
            if (!radar[@"shape"]) radar[@"shape"] = @"Square";
            if (!radar[@"player_glow"]) radar[@"player_glow"] = @YES;
            if (!radar[@"allow_localplayer_team"]) radar[@"allow_localplayer_team"] = @NO;
            if (!radar[@"set_roof_opacity"]) radar[@"set_roof_opacity"] = @YES;
            if (!radar[@"roof_opacity"]) radar[@"roof_opacity"] = @20;
            if (!radar[@"humanoids"]) radar[@"humanoids"] = @NO;
            if (!radar[@"target_display"]) radar[@"target_display"] = @"3D_Parts";
            else if ([radar[@"target_display"] isEqualToString:@"2D Dot"]) radar[@"target_display"] = @"2D_Dot";
            else if ([radar[@"target_display"] isEqualToString:@"3D Parts"]) radar[@"target_display"] = @"3D_Parts";
            [radar removeObjectForKey:@"outlines"];
            [radar removeObjectForKey:@"fill_transparency"];
            [radar removeObjectForKey:@"color"];
            updated[@"radar"] = radar;
            root = updated;
        }
        if ([root[@"whitelist"] isKindOfClass:[NSDictionary class]] && root[@"whitelist"][@"radar"]) {
            NSMutableDictionary* updated = [root mutableCopy];
            NSMutableDictionary* whitelist = [root[@"whitelist"] mutableCopy];
            [whitelist removeObjectForKey:@"radar"];
            updated[@"whitelist"] = whitelist;
            root = updated;
        }
        for (id group in root) {
            id section = root[group];
            if (![section isKindOfClass:[NSDictionary class]])
                return {};
            for (id key in section) {
                id item = section[key];
                if ([item isKindOfClass:[NSArray class]]) {
                    for (id entry in item)
                        if (![entry isKindOfClass:[NSString class]])
                            return {};
                    continue;
                }
                if (![item isKindOfClass:[NSString class]] && ![item isKindOfClass:[NSNumber class]])
                    return {};
                if ([item isKindOfClass:[NSNumber class]] && !std::isfinite([item doubleValue]))
                    return {};
            }
        }
        return keep(root);
    }
}

bool readSettings(const Data& data, const std::string& group, std::string& json) {
    @autoreleasepool {
        id section = object(data)[[NSString stringWithUTF8String:group.c_str()]];
        if (!section) return false;
        NSData* bytes = [NSJSONSerialization dataWithJSONObject:section options:0 error:nil];
        if (!bytes) return false;
        json.assign(static_cast<const char*>(bytes.bytes), bytes.length);
        return true;
    }
}

bool readSettings(const Data& data, std::string& json) {
    @autoreleasepool {
        NSData* bytes = [NSJSONSerialization dataWithJSONObject:object(data)
            options:NSJSONWritingPrettyPrinted | NSJSONWritingSortedKeys error:nil];
        if (!bytes)
            return false;
        json.assign(static_cast<const char*>(bytes.bytes), bytes.length);
        return true;
    }
}

bool updateSettings(Data& data, const std::string& group, const std::string& json) {
    @autoreleasepool {
        NSString* name = [NSString stringWithUTF8String:group.c_str()];
        NSDictionary* old = object(data)[name];
        if (!old)
            return false;

        NSData* bytes = [NSData dataWithBytes:json.data() length:json.size()];
        id patch = [NSJSONSerialization JSONObjectWithData:bytes options:0 error:nil];
        if (![patch isKindOfClass:[NSDictionary class]])
            return false;

        NSMutableDictionary* section = [old mutableCopy];
        for (NSString* key in patch) {
            id before = old[key], after = patch[key];
            if (!before)
                return false;
            bool valid = false;
            if (group == "chams" && [key isEqualToString:@"style"] && [before isKindOfClass:[NSString class]] && [after isKindOfClass:[NSNumber class]] && !boolean(after)) {
                double n = [after doubleValue];
                valid = n == 0 || n == 1;
                if (valid) after = n == 1 ? @"Wireframe" : @"Ghost";
            } else if (bindable(group, [key UTF8String])) {
                std::vector<int> codes;
                valid = !boolean(after) && parse(after, codes, [key isEqualToString:@"trigger"]);
            } else if (boolean(before)) {
                valid = boolean(after);
            } else if ([before isKindOfClass:[NSNumber class]]) {
                valid = [after isKindOfClass:[NSNumber class]] && !boolean(after);
                double n = valid ? [after doubleValue] : 0;
                valid = valid && std::isfinite(n);
                if (CFNumberIsFloatType((__bridge CFNumberRef)before)) {
                    valid = valid && std::abs(n) <= std::numeric_limits<float>::max();
                    if (group == "radar" && [key isEqualToString:@"roof_opacity"])
                        valid = valid && n >= 0 && n <= 100;
                    after = @(n);
                } else {
                    valid = valid && n == std::trunc(n) &&
                        n >= std::numeric_limits<int>::min() &&
                        n <= std::numeric_limits<int>::max();
                    if (valid) after = @(static_cast<int>(n));
                }
            } else if ([before isKindOfClass:[NSString class]]) {
                valid = [after isKindOfClass:[NSString class]];
                if (valid && group == "gamemode" && [key isEqualToString:@"selected"])
                    valid = [@[@"universal", @"dropzone", @"apocalypserising"] containsObject:after];
                if (valid && group == "aimbot" && [key isEqualToString:@"mode"])
                    valid = [after isEqualToString:@"Camera"] ||
                        [after isEqualToString:@"Mouse"] ||
                        [after isEqualToString:@"Relative"] ||
                        [after isEqualToString:@"Silent"] ||
                        [after isEqualToString:@"SilentGrab"];
                if (valid && group == "aimbot" && [key isEqualToString:@"closest_to"])
                    valid = [after isEqualToString:@"Player"] || [after isEqualToString:@"Mouse"] ||
                        [after isEqualToString:@"Hybrid"];
                if (valid && group == "esp" && [key isEqualToString:@"style"])
                    valid = [after isEqualToString:@"2D_Box"] || [after isEqualToString:@"3D_Box"] || [after isEqualToString:@"2D_Camera"] || [after isEqualToString:@"Engine_Chams"];
                if (valid && group == "radar" && [key isEqualToString:@"shape"])
                    valid = [after isEqualToString:@"Square"] || [after isEqualToString:@"Circle"];
                if (valid && group == "radar" && [key isEqualToString:@"target_display"])
                    valid = [after isEqualToString:@"2D_Dot"] || [after isEqualToString:@"3D_Parts"];
                if (valid && group == "chams" && [key isEqualToString:@"style"])
                    valid = [after isEqualToString:@"Wireframe"] || [after isEqualToString:@"Ghost"];
                if (valid && group == "chams" && [key isEqualToString:@"color"])
                    valid = [@[@"Red", @"Green", @"Yellow", @"Blue", @"Pink", @"Cyan", @"Normal"] containsObject:after];
                Range bounds;
                if (valid && rangeValue([before UTF8String], bounds))
                    valid = rangeValue([after UTF8String], bounds);
            } else if ([before isKindOfClass:[NSArray class]]) {
                valid = [after isKindOfClass:[NSArray class]];
                if (valid) {
                    for (id item in after) {
                        if (![item isKindOfClass:[NSString class]]) {
                            valid = false;
                            break;
                        }
                    }
                }
            }
            if (!valid)
                return false;

            section[key] = after;
        }
        NSMutableDictionary* root = [object(data) mutableCopy];
        root[name] = [section copy];
        data = keep([root copy]);
        return true;
    }
}

State::State(const Data& defaults) : initial(defaults), values(defaults) {}

Data State::current() const {
    std::lock_guard hold(lock);
    return values;
}

Data State::defaults() const {
    return initial;
}

bool State::update(const std::string& group, const std::string& json) {
    std::lock_guard hold(lock);
    return updateSettings(values, group, json);
}

bool State::load(const std::string& json) {
    @autoreleasepool {
        NSData* bytes = [NSData dataWithBytes:json.data() length:json.size()];
        id root = [NSJSONSerialization JSONObjectWithData:bytes options:NSJSONReadingJSON5Allowed error:nil];
        if (![root isKindOfClass:[NSDictionary class]])
            return false;

        std::lock_guard hold(lock);
        Data next = values;

        NSMutableDictionary* normalized = [root mutableCopy];
        NSMutableDictionary* chams = [root[@"chams"] isKindOfClass:[NSDictionary class]] ? [root[@"chams"] mutableCopy] : nil;
        BOOL oldChamsOn = [chams[@"enabled"] boolValue];
        if (chams) {
            migrateColor(chams);
            [chams removeObjectsForKeys:@[@"enabled", @"mode", @"solid_fill", @"solid_opacity", @"solid_color"]];
            normalized[@"chams"] = chams;
        }
        if ([root[@"esp"] isKindOfClass:[NSDictionary class]]) {
            NSMutableDictionary* esp = [root[@"esp"] mutableCopy];
            id oldMode = esp[@"mode"];
            if (!esp[@"style"]) esp[@"style"] = oldChamsOn || [oldMode isEqualToString:@"Engine_Chams"] ? @"Engine_Chams" : @"2D_Box";
            if ([esp[@"style"] isKindOfClass:[NSString class]] && [esp[@"style"] isEqualToString:@"Camera"]) esp[@"style"] = @"2D_Camera";
            [esp removeObjectForKey:@"mode"];
            normalized[@"esp"] = esp;
        }
        if ([root[@"whitelist"] isKindOfClass:[NSDictionary class]]) {
            NSMutableDictionary* whitelist = [root[@"whitelist"] mutableCopy];
            [whitelist removeObjectForKey:@"radar"];
            normalized[@"whitelist"] = whitelist;
        }
        [normalized removeObjectForKey:@"game"]; // old name of "gamemode" (clashed with the /game route)
        root = normalized;

        for (NSString* name in root) {
            id section = root[name];
            if (![name isKindOfClass:[NSString class]] || ![section isKindOfClass:[NSDictionary class]])
                return false;
            NSData* data = [NSJSONSerialization dataWithJSONObject:section options:0 error:nil];
            if (!data)
                return false;
            std::string text(static_cast<const char*>(data.bytes), data.length);
            if (!updateSettings(next, name.UTF8String, text))
                return false;
        }

        values = std::move(next);
        return true;
    }
}

bool State::toggle(const std::string& group) {
    std::lock_guard hold(lock);
    bool enabled = values.boolean(group.c_str(), "enabled");
    auto json = enabled ? R"({"enabled":false})" : R"({"enabled":true})";

    return updateSettings(values, group, json);
}

}
