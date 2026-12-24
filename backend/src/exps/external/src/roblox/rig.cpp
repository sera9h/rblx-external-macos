#include "dm.hpp"
#include <chrono>
#include <unordered_map>

namespace rig {

// rigtype checker
Type type(uptr humanoid) {
    if (!memory::valid(humanoid))
        return Type::Unknown;

    int32_t value;
    if (!memory::read(humanoid + Offsets::Humanoid::RigType, &value, sizeof(value)))
        return Type::Unknown;

    if (value == 0)
        return Type::R6;
    if (value == 1)
        return Type::R15;

    return Type::Unknown;
}

// models without a humanoid (bots): tell the rig from their parts
Type infer(uptr model, uptr humanoid) {
    auto known = type(humanoid);
    if (known != Type::Unknown || !memory::valid(model))
        return known;
    if (memory::valid(instance::findFirstChild(model, "UpperTorso")))
        return Type::R15;
    if (memory::valid(instance::findFirstChild(model, "Torso")))
        return Type::R6;
    return Type::Unknown;
}

const char* part(const std::string& name, Type type) {
    if (name == "Head")
        return "Head";
    if (type == Type::Unknown)
        return "";
    if (name == "Torso")
        return type == Type::R6 ? "Torso" : "UpperTorso";
    if (name == "ArmL")
        return type == Type::R6 ? "Left Arm" : "LeftUpperArm";
    if (name == "ArmR")
        return type == Type::R6 ? "Right Arm" : "RightUpperArm";
    if (name == "LegL")
        return type == Type::R6 ? "Left Leg" : "LeftUpperLeg";
    if (name == "LegR")
        return type == Type::R6 ? "Right Leg" : "RightUpperLeg";
    return "";
}

// some games rename the head to hide it. when there is no "Head", take the head-sized part
// with a non standard name that sits right above the torso. cached briefly per character
uptr head(uptr model) {
    if (!memory::valid(model))
        return 0;
    auto named = instance::findFirstChild(model, "Head");
    if (memory::valid(named))
        return named;

    struct Found {
        uptr part;
        std::chrono::steady_clock::time_point at;
    };
    static thread_local std::unordered_map<uptr, Found> cache;
    auto now = std::chrono::steady_clock::now();
    auto it = cache.find(model);
    if (it != cache.end() && now - it->second.at < std::chrono::seconds(1) &&
        (!it->second.part || instance::parent(it->second.part) == model))
        return it->second.part;

    uptr best = 0;
    basepart::Data torso{};
    auto torsoInst = instance::findFirstChild(model, "Torso");
    if (!memory::valid(torsoInst))
        torsoInst = instance::findFirstChild(model, "UpperTorso");
    if (basepart::read(torsoInst, torso)) {
        auto expected = basepart::world(torso, {0, torso.size.y * 0.5f + 0.55f, 0});
        float bestDist = 1.6f * 1.6f;
        for (auto child : instance::children(model)) {
            auto name = instance::name(child);
            if (name == "HumanoidRootPart" || bodyPart(name, Type::R6) || bodyPart(name, Type::R15))
                continue;
            if (!basepart::isaBasePart(instance::className(child)))
                continue;
            basepart::Data part{};
            if (!basepart::read(child, part) || part.size.x > 3 || part.size.y > 3 || part.size.z > 3)
                continue;
            float x = part.pos.x - expected.x, y = part.pos.y - expected.y, z = part.pos.z - expected.z;
            float dist = x * x + y * y + z * z;
            if (dist < bestDist) {
                bestDist = dist;
                best = child;
            }
        }
    }

    if (cache.size() > 256)
        cache.clear();
    cache[model] = {best, now};
    return best;
}

const char* const* chain(int index) {
    static const char* const parts[][3] = {
        {"LeftUpperArm", "LeftLowerArm", "LeftHand"},
        {"RightUpperArm", "RightLowerArm", "RightHand"},
        {"LeftUpperLeg", "LeftLowerLeg", "LeftFoot"},
        {"RightUpperLeg", "RightLowerLeg", "RightFoot"}
    };
    return index >= 0 && index < 4 ? parts[index] : nullptr;
}

bool bodyPart(const std::string& name, Type type) {
    static const char* r6Parts[] = { // https://create.roblox.com/docs/reference/engine/enums/BodyPart
        "Head",
        "Torso",
        "Left Arm",
        "Right Arm",
        "Left Leg",
        "Right Leg"
    };
    static const char* r15Parts[] = { // https://create.roblox.com/docs/reference/engine/enums/BodyPartR15
        "Head",
        "UpperTorso",
        "LowerTorso",
        "LeftUpperArm",
        "RightUpperArm",
        "LeftLowerArm",
        "RightLowerArm",
        "LeftHand",
        "RightHand",
        "LeftUpperLeg",
        "RightUpperLeg",
        "LeftLowerLeg",
        "RightLowerLeg",
        "LeftFoot",
        "RightFoot"
    };

    if (type == Type::R6) {
        for (auto part : r6Parts) {
            if (name == part)
                return true;
        }
    }

    if (type == Type::R15) {
        for (auto part : r15Parts) {
            if (name == part)
                return true;
        }
    }

    return false;
}

}
