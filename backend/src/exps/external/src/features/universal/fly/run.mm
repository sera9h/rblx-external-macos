#include "dm.hpp"
#include <chrono>
#include <thread>

namespace fly {

int run(bool) {
    bool wasOn = false;
    while (!api::stopping()) {
        if (!api::ready() || !features::on(features::Name::Fly)) {
            if (wasOn)
                reset();
            wasOn = api::current()->flying;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        wasOn = true;
        if (!update())
            reset();
    }

    reset();
    return 0;
}

}
