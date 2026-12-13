#include "dm.hpp"
#include <chrono>
#include <thread>
#include <limits>

namespace desync {

static void set(Patch& p, int32_t value, int32_t min, int32_t max) {
    if (!memory::valid(p.addr))
        return;
    if (!p.saved) {
        int32_t current = 0;
        if (!memory::read(p.addr, &current, sizeof(current)) || current < min || current > max)
            return;
        p.original = current;
        p.saved = true;
    }
    memory::write(p.addr, value);
}

static void restore(Patch& p) {
    if (p.saved && memory::valid(p.addr))
        memory::write(p.addr, p.original);
    p = {};
}

int run(bool) {
    Patch rate, bandwidth;
    bool on = false, burst = false;
    uint64_t epoch = 0;
    pid_t pid = 0;

    while (!api::stopping()) {
        auto* client = api::current();
        if (!client)
            break;
        auto next = client->epoch.load();
        if (epoch != next || !api::ready() || !config::current().desync.enabled) {
            if (on) {
                if (pid && pid == memory::machPid()) {
                    restore(rate);
                    restore(bandwidth);
                } else {
                    rate = {};
                    bandwidth = {};
                }
                on = false;
                burst = false;
            }
            epoch = next;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        auto base = memory::base();
        auto rateOffset = static_cast<uintptr_t>(Offsets::FastFlags::S2PhysicsSenderRate);
        auto bandwidthOffset = static_cast<uintptr_t>(Offsets::FastFlags::PhysicsSenderMaxBandwidthBps);
        if (!memory::valid(base) || !rateOffset || !bandwidthOffset) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }
        rate.addr = base + rateOffset;
        bandwidth.addr = base + bandwidthOffset;
        if (!rate.saved || !bandwidth.saved) {
            int32_t r = 0, b = 0;
            if (!memory::read(rate.addr, &r, sizeof(r)) || !memory::read(bandwidth.addr, &b, sizeof(b)) || (!rate.saved && (r < 1 || r > 1000)) || (!bandwidth.saved && (b < 100 || b > 100000000))) {
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                continue;
            }
        }
        if (!on) {
            set(rate, 1, 1, 1000);
            set(bandwidth, 1, 100, 100000000);
            on = true;
            pid = memory::machPid();
            burst = false;
        }

        const auto& cfg = config::current().desync;
        bool active = input::focused() && input::key(cfg.trigger);
        if (active != burst) {
            set(rate, active ? 120 : 1, 1, 1000);
            int32_t value = 1;
            if (active)
                value = bandwidth.saved && bandwidth.original > 0 && bandwidth.original <= std::numeric_limits<int32_t>::max() / 8 ? bandwidth.original * 8 : 320000;
            set(bandwidth, value, 100, 100000000);
            burst = active;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    restore(rate);
    restore(bandwidth);
    return 0;
}

}
