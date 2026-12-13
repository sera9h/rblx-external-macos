#include "dm.hpp"
#include <cmath>
#include <cstdlib>
#include <chrono>
#include <thread>

namespace workspace {

static int number(uptr workspace, const std::string& folder) {
    auto value = instance::findFirstChild(workspace, folder);
    auto children = instance::children(value);
    auto text = instance::name(dump::one(children));
    char* end = nullptr;
    auto result = std::strtol(text.c_str(), &end, 10);
    if (end != text.c_str() + text.size() || result < 0)
        dump::couldntFind();
    return static_cast<int>(result);
}

static Gravity gravity(uptr workspace) {
    std::vector<Gravity> found;
    float wanted = 165.231f;

    for (uptr off = 0; off < 0x1000; off += 8) {
        auto world = memory::read<uptr>(workspace + off);
        if (!memory::valid(world))
            continue;

        for (auto value : dump::matches(world, &wanted, sizeof(wanted), 0x300, 4))
            found.push_back({off, value});
    }

    if (found.empty())
        dump::couldntFind();

    std::vector<Gravity> repeated;
    for (auto value : found) {
        auto object = memory::read<uptr>(workspace + value.world);
        for (auto other : found) {
            if (value.world != other.world && value.value == other.value && object == memory::read<uptr>(workspace + other.world)) {
                repeated.push_back(value);
                break;
            }
        }
    }
    if (!repeated.empty())
        found = std::move(repeated);

    auto result = found.front();
    auto object = memory::read<uptr>(workspace + result.world);

    for (auto value : found) {
        if (memory::read<uptr>(workspace + value.world) != object || value.value != result.value)
            dump::couldntFind();
        if (value.world < result.world)
            result = value;
    }

    return result;
}

static uptr gameTime(uptr workspace) {
    auto fields = arch::fields("DistributedGameTime", "Workspace", workspace);
    if (fields.size() == 1)
        return fields.front();

    std::vector<std::pair<uptr, double>> values;
    for (uptr off = 0; off + sizeof(double) <= 0x1000; off += sizeof(double)) {
        double value = 0;
        if (memory::read(workspace + off, &value, sizeof(value)) && std::isfinite(value) && value >= 0 && value < 10000000)
            values.emplace_back(off, value);
    }

    auto start = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::vector<uptr> found;

    for (auto [off, before] : values) {
        double after = 0;
        if (memory::read(workspace + off, &after, sizeof(after)) && std::isfinite(after) && after - before > elapsed * 0.4 && after - before < elapsed * 2)
            found.push_back(off);
    }

    return dump::one(found);
}

void scan() {
    auto workspace = services::WorkspaceService();
    auto result = gravity(workspace);
    auto world = memory::read<uptr>(workspace + result.world);

    std::vector<uptr> cameras;
    for (auto off : arch::fields("CurrentCamera", "Workspace", workspace)) {
        if (instance::className(memory::read<uptr>(workspace + off)) == "Camera")
            cameras.push_back(off);
    }

    if (cameras.empty()) {
        std::vector<uptr> children;
        for (auto child : instance::children(workspace)) {
            if (instance::className(child) == "Camera")
                children.push_back(child);
        }
        cameras.push_back(dump::pointer(workspace, dump::one(children)));
    }

    auto cameraOffset = dump::one(cameras);
    auto timeOffset = gameTime(workspace);
    auto readOnlyGravity = dump::number(workspace, 165.231f);
    auto fallenPartsDestroyHeight = dump::number(world, -231.232f, 0x400);
    auto worldStepsPerSec = dump::number(world, 240.0f);

    std::vector<uptr> air;
    for (uptr off = 0x50; off < 0x300; off += sizeof(uptr)) {
        auto value = memory::read<uptr>(world + off);
        if (!memory::valid(value))
            continue;

        for (uptr field = 0x8; field < 0x100; field += sizeof(float)) {
            if (std::abs(memory::read<float>(value + field) - 0.201f) <= 0.001f) {
                air.push_back(off);
                break;
            }
        }
    }
    auto airProperties = dump::one(air);

    auto wanted = number(workspace, "PrimCount");
    std::vector<uptr> primitives;

    for (uptr off = 0x100; off < 0x400; off += sizeof(uptr)) {
        auto list = memory::read<uptr>(world + off);
        if (!memory::valid(list))
            continue;

        int count = 0;
        for (int i = 0; i <= wanted + 64; ++i) {
            auto primitive = memory::read<uptr>(list + i * sizeof(uptr));
            if (!memory::valid(primitive))
                break;
            if (memory::read<int>(primitive + 0x8) == 0x6)
                ++count;
        }

        if (count == wanted)
            primitives.push_back(off);
    }
    if (primitives.empty())
        dump::couldntFind();
    auto primitiveOffset = primitives.front();
    auto primList = memory::read<uptr>(world + primitiveOffset);
    for (auto off : primitives)
        if (memory::read<uptr>(world + off) != primList)
            dump::couldntFind();

    dump::add("Workspace::CurrentCamera", cameraOffset);
    dump::add("Workspace::DistributedGameTime", timeOffset);
    dump::add("Workspace::ReadOnlyGravity", readOnlyGravity);
    dump::add("Workspace::World", result.world);
    dump::add("World::AirProperties", airProperties);
    dump::add("World::FallenPartsDestroyHeight", fallenPartsDestroyHeight);
    dump::add("World::Gravity", result.value);
    dump::add("World::Primitives", primitiveOffset);
    dump::add("World::worldStepsPerSec", worldStepsPerSec);
}

}
