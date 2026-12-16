#include "dm.hpp"
#import <Cocoa/Cocoa.h>
#include <chrono>
#include <thread>

namespace aimbot {

int run(bool) {
    uptr target = 0;
    std::string closest;

    while (!api::stopping()) {
        @autoreleasepool {
            bool menu = false;
            if (!api::ready() || !localplayer::menuIsOpened(menu) || menu ||
                !features::on(features::Name::Aimbot)) {
                silentReset();
                target = 0;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                continue;
            }

            bool silent = aimbot::silent();
            if (closest != config::current().aimbot.closestTo) {
                closest = config::current().aimbot.closestTo;
                target = 0;
            }
            bool held = silent || aimbot::held();

            if (!silent)
                silentReset();

            // if the trigger keybind is being held down, then we will keep aiming at the target's selected bodypart until the trigger is released
            if ((silent || input::focused()) && held) {
                bool mouse = config::current().aimbot.mode == "Mouse";
                bool relative = config::current().aimbot.mode == "Relative";
                bool aimed;
                if (silent)
                    aimed = silentMode(memory::base(), target);
                else if (relative)
                    aimed = relativeMode(memory::base(), target);
                else if (mouse)
                    aimed = mouseMode(memory::base(), target);
                else
                    aimed = cameraMode(memory::base(), target);

                // ~240 Hz while aiming the camera
                std::this_thread::sleep_for(!aimed || mouse || relative || silent ? std::chrono::microseconds(5000) : std::chrono::microseconds(4000));
            } else {
                silentReset();
                target = 0;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
    }

    for (int i = 0; i < 1000 && !silentReset(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));

    return 0;
}

}
