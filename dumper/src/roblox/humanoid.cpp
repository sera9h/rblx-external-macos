#include "dm.hpp"

namespace humanoid {

static uptr state(uptr humanoid) {
    std::vector<uptr> found;

    for (uptr off = 0; off < 0x1000; off += 8) {
        auto object = memory::read<uptr>(humanoid + off);
        if (rtti::name(object) == "RBX::HUMAN::Running")
            found.push_back(off);
    }

    return dump::one(found);
}

static uptr stateId(uptr running, uptr seated) {
    if (rtti::name(seated) != "RBX::HUMAN::Seated")
        dump::couldntFind();

    int value = 8;
    std::vector<uptr> found;
    for (auto off : dump::matches(running, &value, sizeof(value), 0x100)) {
        if (memory::read<int>(seated + off) == 13)
            found.push_back(off);
    }
    return dump::one(found);
}

static uptr jump(uptr humanoid, uptr r6, uptr hum3, uptr hum4, uptr start, uptr end) {
    std::vector<uptr> found;

    for (uptr off = start; off < end; ++off) {
        auto a = memory::read<bool>(humanoid + off);
        auto b = memory::read<bool>(r6 + off);
        auto c = memory::read<bool>(hum3 + off);
        auto d = memory::read<bool>(hum4 + off);

        if (!a && !b && c && !d)
            found.push_back(off);
    }

    return dump::one(found);
}

static uptr autoJump(uptr hum4, uptr hum5, uptr hum6, uptr hum7, uptr start, uptr end) {
    std::vector<uptr> found;

    for (uptr off = start; off < end; ++off) {
        auto a = memory::read<bool>(hum4 + off);
        auto b = memory::read<bool>(hum5 + off);
        auto c = memory::read<bool>(hum6 + off);
        auto d = memory::read<bool>(hum7 + off);

        if (a && !b && !c && d)
            found.push_back(off);
    }

    return dump::one(found);
}

static uptr walkspeedCheck(uptr humanoid, uptr walkspeed) {
    auto speed = 18.827f;
    auto found = dump::matches(humanoid, &speed, sizeof(speed), 0x1000);

    if (found.size() != 2)
        dump::couldntFind();
    if (found[0] == walkspeed)
        return found[1];
    if (found[1] == walkspeed)
        return found[0];

    dump::couldntFind();
}

static uptr rootPart(uptr sitting, uptr root) {
    if (!arch::isX86())
        return dump::property("RootPart", "Humanoid");

    std::vector<uptr> found;
    for (auto off : arch::fields("RootPart", "Humanoid", sitting)) {
        if (memory::read<uptr>(sitting + off) == root)
            found.push_back(off);
    }
    return dump::one(found);
}

void scan(uptr humanoid) {
    auto workspace = services::WorkspaceService();
    auto r6 = instance::findFirstChild(workspace, "Humanoid");
    auto hum3 = instance::findFirstChild(workspace, "Humanoid3");
    auto hum4 = instance::findFirstChild(workspace, "Humanoid4");
    auto hum5 = instance::findFirstChild(workspace, "Humanoid5");
    auto hum6 = instance::findFirstChild(workspace, "Humanoid6");
    auto hum7 = instance::findFirstChild(workspace, "Humanoid7");

    auto noob = instance::walk(workspace, "Noob.Humanoid");
    auto sitting = instance::walk(workspace, "SIT.Humanoid");
    auto sittingRoot = instance::walk(workspace, "SIT.HumanoidRootPart");
    auto seat = instance::findFirstChild(workspace, "Seat");

    auto walkspeed = dump::property("WalkSpeed", "Humanoid");
    auto rigType = dump::property("RigType", "Humanoid");
    auto useJumpPower = dump::property("UseJumpPower", "Humanoid");
    auto stateField = state(humanoid);
    auto currentState = memory::read<uptr>(humanoid + stateField);

    dump::add("Humanoid::Health", dump::property("Health", "Humanoid"));
    dump::add("Humanoid::MaxHealth", dump::property("MaxHealth", "Humanoid"));
    dump::add("Humanoid::FloorMaterial", dump::number(humanoid, 1056));
    dump::add("Humanoid::HipHeight", dump::property("HipHeight", "Humanoid"));
    dump::add("Humanoid::MaxSlopeAngle", dump::property("MaxSlopeAngle", "Humanoid"));
    dump::add("Humanoid::Walkspeed", walkspeed);
    dump::add("Humanoid::WalkspeedCheck", walkspeedCheck(humanoid, walkspeed));
    dump::add("Humanoid::CameraOffset", dump::property("CameraOffset", "Humanoid"));
    dump::add("Humanoid::MoveDirection", dump::vector(noob, {-0.6884002f, 0.43886614f, 0.5774962f}));
    dump::add("Humanoid::MoveToPart", dump::property("WalkToPart", "Humanoid"));
    dump::add("Humanoid::MoveToPoint", dump::property("WalkToPoint", "Humanoid"));
    dump::add("Humanoid::RootPart", rootPart(sitting, sittingRoot));
    dump::add("Humanoid::SeatPart", dump::pointer(sitting, seat));
    dump::add("Humanoid::TargetPoint", dump::property("TargetPoint", "Humanoid"));
    dump::add("Humanoid::Jump", jump(humanoid, r6, hum3, hum4, rigType, useJumpPower + 1));
    dump::add("Humanoid::JumpHeight", dump::property("JumpHeight", "Humanoid"));
    dump::add("Humanoid::JumpPower", dump::property("JumpPower", "Humanoid"));
    dump::add("Humanoid::UseJumpPower", useJumpPower);
    dump::add("Humanoid::DisplayDistanceType", dump::property("DisplayDistanceType", "Humanoid"));
    dump::add("Humanoid::DisplayName", dump::string(r6, "wow"));
    dump::add("Humanoid::HealthDisplayDistance", dump::number(r6, 734.457f));
    dump::add("Humanoid::HealthDisplayType", dump::property("HealthDisplayType", "Humanoid"));
    dump::add("Humanoid::NameDisplayDistance", dump::number(r6, 342.789f));
    dump::add("Humanoid::NameOcclusion", dump::property("NameOcclusion", "Humanoid"));
    dump::add("Humanoid::RigType", rigType);
    dump::add("Humanoid::AutomaticScalingEnabled", dump::property("AutomaticScalingEnabled", "Humanoid"));
    dump::add("Humanoid::AutoJumpEnabled", autoJump(hum4, hum5, hum6, hum7, rigType, useJumpPower + 1));
    dump::add("Humanoid::AutoRotate", dump::property("AutoRotate", "Humanoid"));
    dump::add("Humanoid::BreakJointsOnDeath", dump::property("BreakJointsOnDeath", "Humanoid"));
    dump::add("Humanoid::EvaluateStateMachine", dump::property("EvaluateStateMachine", "Humanoid"));
    dump::add("Humanoid::PlatformStand", dump::property("PlatformStand", "Humanoid"));
    dump::add("Humanoid::RequiresNeck", dump::property("RequiresNeck", "Humanoid"));
    dump::add("Humanoid::Sit", dump::property("Sit", "Humanoid"));
    dump::add("Humanoid::State", stateField);
    dump::add("HumanoidState::Id", stateId(currentState, memory::read<uptr>(sitting + stateField)));
}

}
