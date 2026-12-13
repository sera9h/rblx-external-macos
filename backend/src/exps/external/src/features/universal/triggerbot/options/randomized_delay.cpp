#include "dm.hpp"
#include <stdlib.h>
#include <algorithm>

namespace triggerbot {

int delay() {
    const auto& settings = config::current().triggerbot;
    auto ms = std::max(settings.delay, 25);

    if (settings.randomizedDelay.enabled) {
        auto min = std::max(settings.randomizedDelay.min, 0);
        auto max = std::max(settings.randomizedDelay.max, min);
        ms += min + arc4random_uniform(static_cast<uint32_t>(max - min) + 1);
    }
    return ms;
}

}
