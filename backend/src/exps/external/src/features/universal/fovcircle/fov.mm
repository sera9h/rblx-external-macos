#import <Cocoa/Cocoa.h>
#include "dm.hpp"
#include <algorithm>
#include <cstdlib>

extern "C" float frameWidth(void);
extern "C" float frameHeight(void);

static NSColor* circleColor(void) {
    auto color = config::current().fovcircle.color;
    auto rgb = std::strtoul(color.c_str() + 1, nullptr, 16);

    return [NSColor colorWithSRGBRed:((rgb >> 16) & 0xff) / 255.0f green:((rgb >> 8) & 0xff) / 255.0f blue:(rgb & 0xff) / 255.0f alpha:1.0f];
}

extern "C" void drawFov(NSRect bounds, NSPoint mouse) {
    if (!config::current().fovcircle.enabled)
        return;

    float width = frameWidth();
    float height = frameHeight();
    if (width <= 0 || height <= 0)
        return;

    CGFloat x = config::current().fovcircle.radius * bounds.size.width / width;
    CGFloat y = config::current().fovcircle.radius * bounds.size.height / height;
    NSPoint center = config::current().aimbot.mode == "Mouse" ? mouse : NSMakePoint(NSMidX(bounds), NSMidY(bounds));
    NSRect circle = NSMakeRect(center.x - x, center.y - y, x * 2, y * 2);
    NSBezierPath* line = [NSBezierPath bezierPathWithOvalInRect:circle];
    NSColor* color = circleColor();

    if (config::current().fovcircle.fill) {
        CGFloat alpha = 1.0f - std::clamp(config::current().fovcircle.fillTransparency, 0.0f, 100.0f) / 100.0f;
        [[color colorWithAlphaComponent:alpha] setFill];
        [line fill];
    }
    [[NSColor colorWithWhite:0 alpha:0.8] setStroke];
    line.lineWidth = config::current().fovcircle.thickness + 2;
    [line stroke];
    [color setStroke];
    line.lineWidth = config::current().fovcircle.thickness;
    [line stroke];
}
