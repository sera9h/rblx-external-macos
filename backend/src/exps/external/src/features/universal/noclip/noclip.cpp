#include "dm.hpp"
#include <chrono>
#include <csignal>
#include <thread>
#include <unordered_map>

namespace noclip {

static volatile sig_atomic_t running = 1;

static void quit(int) {
    running = 0;
}

static void update(uintptr_t inst, std::unordered_map<uintptr_t, uintptr_t>& saved) {
    for (auto child : instance::children(inst)) {
        if (basepart::isaBasePart(instance::className(child))) {
            auto primitive = memory::read<uintptr_t>(child + Offsets::BasePart::Primitive);
            uint8_t flags = 0;
            if (memory::valid(primitive) && memory::read(primitive + Offsets::Primitive::Flags, &flags, sizeof(flags))) {
                if (flags & Offsets::PrimitiveFlags::CanCollide) {
                    saved[child] = primitive;
                }

                flags &= ~Offsets::PrimitiveFlags::CanCollide;
                memory::write(primitive + Offsets::Primitive::Flags, flags);
            }
        }
        update(child, saved);
    }
}

static void rst(std::unordered_map<uintptr_t, uintptr_t>& saved) {
    if (gov::game(memory::base()) != api::current()->game) {
        saved.clear();
        return;
    }
    for (auto [inst, primitive] : saved) {
        if (memory::read<uintptr_t>(inst + Offsets::BasePart::Primitive) != primitive)
            continue;

        uint8_t flags = 0;
        if (memory::read(primitive + Offsets::Primitive::Flags, &flags, sizeof(flags))) {
            flags |= Offsets::PrimitiveFlags::CanCollide;
            memory::write(primitive + Offsets::Primitive::Flags, flags);
        }
    }
    saved.clear();
}

int run(bool background) {
    if (!background)
        std::signal(SIGINT, quit);

    std::unordered_map<uintptr_t, uintptr_t> saved;
    uintptr_t character = 0;
    bool wasOn = false;
    uint64_t epoch = 0;

    while (background || running) {
        if (epoch != api::current()->epoch) {
            saved.clear();
            character = 0;
            wasOn = false;
            epoch = api::current()->epoch;
        }
        if (!api::ready() || !features::on(features::Name::Noclip)) {
            if (wasOn)
                rst(saved);
            wasOn = false;
            character = 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        wasOn = true;
        auto local = localplayer::get();
        auto current = local.character;
        if (current != character) {
            saved.clear();
            character = current;
        }

        if (memory::valid(character))
            update(character, saved);
    }

    rst(saved);

    return 0;
}

}
