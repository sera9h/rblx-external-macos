#include "dm.hpp"
#import <Cocoa/Cocoa.h>
#include <algorithm>
#include <chrono>
#include <thread>

namespace freecam {

int run(bool) {
    auto last = std::chrono::steady_clock::now();
    bool wasOn = false;

    while (!api::stopping()) {
        @autoreleasepool {
            if (!api::ready() || !features::on(features::Name::Freecam)) {
                if (wasOn)
                    reset();
                wasOn = false;
                last = std::chrono::steady_clock::now();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                continue;
            }

            if (api::current()->flying) {
                last = std::chrono::steady_clock::now();
                continue;
            }

            wasOn = true;
            auto now = std::chrono::steady_clock::now();
            float seconds = std::chrono::duration<float>(now - last).count();
            last = now;

            float x = 0;
            float y = 0;
            float z = 0;

            if (input::focused()) {
                x = input::key(config::current().fly.right) - input::key(config::current().fly.left);
                y = input::key(config::current().fly.up) - input::key(config::current().fly.down);
                z = input::key(config::current().fly.forward) - input::key(config::current().fly.back);
            } else {
                seconds = 0;
            }

            if (!update(x, y, z, std::min(seconds, 0.05f)))
                reset();
        }
    }

    reset();
    return 0;
}

}
