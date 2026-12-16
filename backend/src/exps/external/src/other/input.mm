#include "dm.hpp"
#import <Cocoa/Cocoa.h>
#import <ApplicationServices/ApplicationServices.h>
#include <array>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <cmath>

extern "C" bool rbxWindow(pid_t pid, NSRect* out, CGWindowID* id);

namespace input {

static std::array<std::atomic<pid_t>, 160> presses{};
static std::atomic<uint64_t> change = 0;

static CGEventRef keyEvent(CGEventTapProxy, CGEventType type, CGEventRef event, void*) {
    if (CGEventGetIntegerValueField(event, kCGEventSourceUserData) == clickEvent)
        return event;

    if (type == kCGEventKeyDown) {
        if (CGEventGetIntegerValueField(event, kCGKeyboardEventAutorepeat))
            return event;

        auto code = static_cast<size_t>(CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode));
        if (code < presses.size()) {
            @autoreleasepool {
                presses[code] = [NSWorkspace sharedWorkspace].frontmostApplication.processIdentifier;
            }
        }
    } else if (type == kCGEventFlagsChanged) {
        auto code = static_cast<CGKeyCode>(CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode));
        if (!CGEventSourceKeyState(kCGEventSourceStateHIDSystemState, code))
            return event;
        if (code < presses.size()) {
            @autoreleasepool {
                presses[code] = [NSWorkspace sharedWorkspace].frontmostApplication.processIdentifier;
            }
        }
    } else if (type == kCGEventLeftMouseDown || type == kCGEventRightMouseDown || type == kCGEventOtherMouseDown) {
        auto code = CGEventGetIntegerValueField(event, kCGMouseEventButtonNumber);
        if (code >= 0 && code < 32) {
            @autoreleasepool {
                presses[128 + code] = [NSWorkspace sharedWorkspace].frontmostApplication.processIdentifier;
            }
        }
    } else {
        return event;
    }

    ++change;
    return event;
}

static void listen() {
    auto events = CGEventMaskBit(kCGEventKeyDown) | CGEventMaskBit(kCGEventFlagsChanged) |
        CGEventMaskBit(kCGEventLeftMouseDown) | CGEventMaskBit(kCGEventRightMouseDown) | CGEventMaskBit(kCGEventOtherMouseDown);
    // fails while input monitoring isn't allowed: keep trying so keys start working once it is
    CFMachPortRef tap = nullptr;
    while (!(tap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionListenOnly, events, keyEvent, nullptr)))
        std::this_thread::sleep_for(std::chrono::seconds(2));

    auto source = CFMachPortCreateRunLoopSource(nullptr, tap, 0);
    CFRunLoopAddSource(CFRunLoopGetCurrent(), source, kCFRunLoopCommonModes);
    CGEventTapEnable(tap, true);
    CFRunLoopRun();
}

static void start() {
    static std::once_flag once;
    std::call_once(once, [] { std::thread(listen).detach(); });
}

bool key(int code) {
    if (code < 0 || code >= 128)
        return false;

    return CGEventSourceKeyState(kCGEventSourceStateHIDSystemState, static_cast<CGKeyCode>(code));
}

bool key(const std::vector<int>& codes) {
    if (codes.empty())
        return false;

    for (int code : codes) {
        if (!held(code))
            return false;
    }
    return true;
}

// https://eastmanreference.com/complete-list-of-applescript-key-codes
bool tap(int code) {
    auto pid = memory::machPid();
    if (pid <= 0)
        return false;

    auto down = CGEventCreateKeyboardEvent(nullptr, static_cast<CGKeyCode>(code), true);
    auto up = CGEventCreateKeyboardEvent(nullptr, static_cast<CGKeyCode>(code), false);
    if (!down || !up) {
        if (down) CFRelease(down);
        if (up) CFRelease(up);
        return false;
    }

    CGEventSetFlags(down, 0);
    CGEventSetFlags(up, 0);
    CGEventPostToPid(pid, down);
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    CGEventPostToPid(pid, up);
    CFRelease(down);
    CFRelease(up);
    return true;
}

bool button(int code) {
    return CGEventSourceButtonState(kCGEventSourceStateHIDSystemState, static_cast<CGMouseButton>(code));
}

bool held(int code) {
    if (code >= 128 && code < 160)
        return button(code - 128);
    return key(code);
}

bool button(const std::vector<int>& codes) {
    return key(codes);
}

bool position(const visual::State& state, visual::Vec2& point) {
    NSRect bounds;
    if (state.width <= 0 || state.height <= 0 || !rbxWindow(memory::machPid(), &bounds, nullptr))
        return false;

    NSPoint mouse = [NSEvent mouseLocation];
    float scale = state.width / bounds.size.width;
    point.x = (mouse.x - bounds.origin.x) * scale;
    point.y = state.height - (mouse.y - bounds.origin.y) * scale;

    return point.x >= 0 && point.x <= state.width && point.y >= 0 && point.y <= state.height;
}

bool move(const visual::State& state, const visual::Vec2& point) {
    if (!std::isfinite(point.x) || !std::isfinite(point.y))
        return false;
    if (point.x < 0 || point.x > state.width || point.y < 0 || point.y > state.height)
        return false;

    NSRect bounds;
    if (state.width <= 0 || state.height <= 0 || !rbxWindow(memory::machPid(), &bounds, nullptr))
        return false;

    float scale = bounds.size.width / state.width;
    CGPoint mouse = CGPointMake(bounds.origin.x + point.x * scale,
        NSMaxY([NSScreen screens].firstObject.frame) - bounds.origin.y - (state.height - point.y) * scale);

    return focused() && CGWarpMouseCursorPosition(mouse) == kCGErrorSuccess;
}

// sends a mouse movement (deltas) to roblox instead of warping the cursor.
// games with a locked mouse / custom camera only turn the view from these deltas.
bool nudge(float dx, float dy) {
    static thread_local float restX = 0.0f, restY = 0.0f;
    if (!std::isfinite(dx) || !std::isfinite(dy) || !focused())
        return false;

    // keep the fractions so slow movements still add up
    restX += dx;
    restY += dy;
    int x = static_cast<int>(std::lround(restX));
    int y = static_cast<int>(std::lround(restY));
    if (!x && !y)
        return true;
    restX -= x;
    restY -= y;

    // while a button is held the app expects drag events, not plain moves
    CGEventType type = kCGEventMouseMoved;
    CGMouseButton which = kCGMouseButtonLeft;
    if (button(0)) {
        type = kCGEventLeftMouseDragged;
    } else if (button(1)) {
        type = kCGEventRightMouseDragged;
        which = kCGMouseButtonRight;
    } else if (button(2) || button(3) || button(4)) {
        type = kCGEventOtherMouseDragged;
        which = kCGMouseButtonCenter;
    }

    CGEventRef probe = CGEventCreate(nullptr);
    CGPoint at = probe ? CGEventGetLocation(probe) : CGPointZero;
    if (probe)
        CFRelease(probe);

    CGEventRef event = CGEventCreateMouseEvent(nullptr, type, at, which);
    if (!event)
        return false;
    CGEventSetIntegerValueField(event, kCGMouseEventDeltaX, x);
    CGEventSetIntegerValueField(event, kCGMouseEventDeltaY, y);
    CGEventPostToPid(memory::machPid(), event);
    CFRelease(event);
    return true;
}

bool pressed(int code) {
    if (code < 0 || code >= 128)
        return false;

    auto* client = api::current();
    return client && client->keys[code].exchange(false);
}

pid_t take(int code) {
    start();
    return presses[code].exchange(0);
}

static bool front() {
    @autoreleasepool {
        NSRunningApplication* app = [NSWorkspace sharedWorkspace].frontmostApplication;
        if (!app)
            return false;

        NSString* id = app.bundleIdentifier;
        if (!id)
            return false;

        return std::string(id.UTF8String) == "com.roblox.RobloxPlayer" &&
            (!api::current() || app.processIdentifier == memory::machPid());
    }
}

void update() {
    auto* client = api::current();
    if (!client)
        return;

    if (!front()) {
        client->input = false;
        client->inputId = UINT64_MAX;
        return;
    }

    auto id = change.load();
    if (client->inputId == id)
        return;

    bool menu = false;
    bool textbox = false;
    client->input = localplayer::menuIsOpened(menu) && !menu &&
        localplayer::textboxIsFocused(textbox) && !textbox;
    client->inputId = id;
}

bool focused() {
    auto* client = api::current();
    if (!client)
        return front();

    if (client->inputId != change.load() && client->inputId != UINT64_MAX)
        update();

    return client->input.load(std::memory_order_relaxed) && client->inputId == change.load();
}

bool flyFocused() {
    return focused();
}

}
