#include "dm.hpp"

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

// models without a humanoid (e.g. apocalypse rising zombies): tell the rig from its parts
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
