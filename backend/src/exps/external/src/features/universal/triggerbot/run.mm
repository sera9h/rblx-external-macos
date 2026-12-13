#import <ApplicationServices/ApplicationServices.h>
#include "dm.hpp"
#include <chrono>
#include <thread>

namespace triggerbot {

static bool over() {
    auto pid = memory::machPid();
    if (!pid)
        return false;

    CGEventRef event = CGEventCreate(nullptr);
    if (!event)
        return false;
    CGPoint p = CGEventGetLocation(event);
    CFRelease(event);

    auto windows = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
    if (!windows)
        return false;

    bool hit = false;
    auto n = CFArrayGetCount(windows);
    for (CFIndex i = 0; i < n && !hit; i++) {
        auto info = static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(windows, i));
        int owner = 0;
        int layer = -1;
        auto ownerRef = static_cast<CFNumberRef>(CFDictionaryGetValue(info, kCGWindowOwnerPID));
        auto layerRef = static_cast<CFNumberRef>(CFDictionaryGetValue(info, kCGWindowLayer));
        if (!ownerRef || !layerRef)
            continue;
        CFNumberGetValue(ownerRef, kCFNumberIntType, &owner);
        CFNumberGetValue(layerRef, kCFNumberIntType, &layer);
        if (owner != pid || layer != 0)
            continue;

        CGRect rect{};
        auto bounds = static_cast<CFDictionaryRef>(CFDictionaryGetValue(info, kCGWindowBounds));
        if (bounds && CGRectMakeWithDictionaryRepresentation(bounds, &rect))
            hit = CGRectContainsPoint(rect, p);
    }
    CFRelease(windows);
    return hit;
}

int run(bool) {
    CGEventSourceRef source = CGEventSourceCreate(kCGEventSourceStatePrivate);
    if (!source)
        return 1;
    CGEventSourceSetLocalEventsSuppressionInterval(source, 0);

    auto post = [](CGEventRef event) {
        if (event)
            CGEventPost(kCGHIDEventTap, event);
    };

    auto next = std::chrono::steady_clock::time_point{};
    auto reaction = std::chrono::steady_clock::time_point{};
    uintptr_t seen = 0;
    CGEventRef up = nullptr;
    while (true) {
        bool menu = false;
        if (!api::ready() || !localplayer::menuIsOpened(menu) || menu ||
            !features::on(features::Name::Triggerbot)) {
            if (up) {
                post(up);
                CFRelease(up);
                up = nullptr;
            }
            seen = 0;
            next = {};
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        auto now = std::chrono::steady_clock::now();
        if (up) {
            if (now < next && input::focused()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                continue;
            }

            post(up);
            CFRelease(up);
            up = nullptr;
            next = std::chrono::steady_clock::now() + std::chrono::milliseconds(delay());
            continue;
        }

        if (!input::focused()) {
            seen = 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        bool silent = features::on(features::Name::Aimbot) && aimbot::silent();
        auto player = silent ? api::current()->silentTarget.load() : target(memory::base());
        if (!player) {
            seen = 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }
        if (player != seen) {
            seen = player;
            next = {};
            reaction = std::chrono::steady_clock::now() + std::chrono::milliseconds(reactionTime());
        }
        if (now < next) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }
        if (std::chrono::steady_clock::now() < reaction) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        if (!over()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        CGEventRef event = CGEventCreate(nullptr);
        if (!event)
            continue;
        CGPoint position = CGEventGetLocation(event);
        CFRelease(event);

        CGEventRef down = CGEventCreateMouseEvent(source, kCGEventLeftMouseDown, position, kCGMouseButtonLeft);
        up = CGEventCreateMouseEvent(source, kCGEventLeftMouseUp, position, kCGMouseButtonLeft);
        if (down && up && input::focused()) {
            CGEventSetIntegerValueField(down, kCGEventSourceUserData, input::clickEvent);
            CGEventSetIntegerValueField(up, kCGEventSourceUserData, input::clickEvent);
            CGEventSetIntegerValueField(down, kCGMouseEventClickState, 1);
            CGEventSetIntegerValueField(up, kCGMouseEventClickState, 1);
            post(down);
            next = std::chrono::steady_clock::now() + std::chrono::milliseconds(25);
        } else {
            if (up)
                CFRelease(up);
            up = nullptr;
        }
        if (down)
            CFRelease(down);
    }
}

}
