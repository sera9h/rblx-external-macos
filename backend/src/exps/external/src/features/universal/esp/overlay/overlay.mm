#include "dm.hpp"
#import <Cocoa/Cocoa.h>
#import <CoreText/CoreText.h>
#include <array>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <libproc.h>
#include <unordered_map>
#include <unistd.h>

// thank you @limnixz for the concept designs <3

#ifndef FONTS
#define FONTS ""
#endif

static CGFontRef glyphs(const char* file) {
    std::array<char, PROC_PIDPATHINFO_MAXSIZE> binary{};
    auto length = proc_pidpath(getpid(), binary.data(), static_cast<uint32_t>(binary.size()));
    NSString* path = nil;
    if (length > 0 && static_cast<size_t>(length) < binary.size()) {
        NSString* exe = [NSString stringWithUTF8String:binary.data()];
        NSString* contents = [[exe stringByDeletingLastPathComponent] stringByDeletingLastPathComponent];
        NSString* folder = [contents stringByAppendingPathComponent:@"Resources/fonts"];
        path = [folder stringByAppendingPathComponent:[NSString stringWithUTF8String:file]];
    }
    if (!path || ![[NSFileManager defaultManager] fileExistsAtPath:path])
        path = [NSString stringWithFormat:@"%s/%s", FONTS, file];

    NSData* data = [NSData dataWithContentsOfFile:path];
    if (!data)
        return NULL;

    CGDataProviderRef provider = CGDataProviderCreateWithCFData((__bridge CFDataRef)data);
    if (!provider)
        return NULL;

    CGFontRef font = CGFontCreateWithDataProvider(provider);
    CGDataProviderRelease(provider);
    return font;
}

static NSFont* cera(CGFloat size, NSFontWeight weight) {
    static CGFontRef regular = NULL;
    static CGFontRef medium = NULL;
    static bool loaded = false;
    static NSMutableDictionary* cache = nil;

    if (!loaded) {
        regular = glyphs("Cera Pro Regular.otf");
        medium = glyphs("Cera Pro Medium.otf");
        loaded = true;
    }
    if (!cache)
        cache = [NSMutableDictionary dictionary];

    NSNumber* key = @((int)lroundf((float)size * 2.0f) * 8 + (weight == NSFontWeightMedium ? 1 : 0));
    NSFont* font = cache[key];
    if (font)
        return font;

    NSFont* system = [NSFont systemFontOfSize:size weight:weight];
    CGFontRef file = weight == NSFontWeightMedium ? medium : regular;
    CTFontRef ref = file ? CTFontCreateWithGraphicsFont(file, size, NULL, NULL) : NULL;
    font = ref ? (__bridge_transfer NSFont*)ref : system;

    cache[key] = font;
    return font;
}

static NSColor* barTrack(void) {
    static NSColor* color = nil;
    if (!color)
        color = [NSColor colorWithSRGBRed:0.055f green:0.055f blue:0.062f alpha:0.90f];
    return color;
}

static NSColor* frameColor(const esp::Frame& frame) {
    return [NSColor colorWithSRGBRed:frame.color[0] green:frame.color[1] blue:frame.color[2] alpha:1.0f];
}

static NSColor* strokeColor(NSColor* team) {
    CGFloat hue = 0;
    CGFloat saturation = 0;
    CGFloat brightness = 0;
    [team getHue:&hue saturation:&saturation brightness:&brightness alpha:NULL];
    hue = fmodf(hue + 3.0f / 360.0f, 1.0f);
    saturation = fmaxf(saturation - 0.08f, 0.0f);
    return [NSColor colorWithCalibratedHue:hue saturation:saturation brightness:brightness alpha:1.0f];
}

static NSGradient* nameGradient(NSColor* team) {
    CGFloat red = 0;
    CGFloat green = 0;
    CGFloat blue = 0;
    [team getRed:&red green:&green blue:&blue alpha:NULL];

    int r = (int)lroundf(red * 255.0f);
    int g = (int)lroundf(green * 255.0f);
    int b = (int)lroundf(blue * 255.0f);
    uint32_t key = (r << 16) | (g << 8) | b;
    static NSCache* cache = nil;
    if (!cache)
        cache = [NSCache new];

    NSNumber* cacheKey = @(key);
    NSGradient* old = [cache objectForKey:cacheKey];
    if (old)
        return old;

    NSGradient* gradient = [[NSGradient alloc] initWithColorsAndLocations:
        [team colorWithAlphaComponent:0.01f], 0.0f,
        [team colorWithAlphaComponent:0.20f], 0.75f,
        [team colorWithAlphaComponent:0.35f], 1.0f,
        nil];
    [cache setObject:gradient forKey:cacheKey];
    return gradient;
}

static NSDictionary* textAttrs(NSFont* font, NSColor* stroke, NSColor* color) {
    return @{
        NSFontAttributeName: font,
        NSForegroundColorAttributeName: color,
        NSStrokeColorAttributeName: stroke,
        NSStrokeWidthAttributeName: @(-3.0f)
    };
}

static void drawNameplate(const esp::Frame& frame, const NSRect& box, CGFloat gap, CGFloat line, NSColor* team, NSColor* stroke, bool nameOn, bool healthOn) {
    CGFloat h = NSHeight(box);
    CGFloat size = fmaxf(h * 0.055f, 11.0f);
    CGFloat pad = size * 0.7f;
    CGFloat space = size * 0.9f;
    CGFloat height = size * 2.0f;

    NSString* name = nameOn ? [NSString stringWithUTF8String:frame.name.c_str()] : @"";
    NSString* value = healthOn ? [NSString stringWithFormat:@"%.0f / %.0f HP", frame.health, frame.maxHealth] : @"";
    NSFont* font = cera(size, NSFontWeightMedium);
    NSDictionary* attrs = @{NSFontAttributeName: font};
    NSSize nsize = nameOn ? [name sizeWithAttributes:attrs] : NSZeroSize;
    NSSize vsize = healthOn ? [value sizeWithAttributes:attrs] : NSZeroSize;

    CGFloat text = nsize.width + vsize.width + (nameOn && healthOn ? space : 0.0f);
    CGFloat width = fmaxf(text + pad * 2, box.size.width);
    NSRect tag = NSMakeRect(NSMidX(box) - width / 2, NSMinY(box) - height - gap - line, width, height);
    if (NSMinY(tag) < 0)
        tag.origin.y = 0;

    NSBezierPath* path = [NSBezierPath bezierPathWithRect:tag];
    [NSGraphicsContext saveGraphicsState];
    [path addClip];
    [nameGradient(team) drawFromPoint:NSMakePoint(NSMidX(tag), NSMinY(tag)) toPoint:NSMakePoint(NSMidX(tag), NSMaxY(tag)) options:0];
    [NSGraphicsContext restoreGraphicsState];

    [stroke setStroke];
    NSBezierPath* outline = [NSBezierPath bezierPathWithRect:NSInsetRect(tag, -line * 0.5f, -line * 0.5f)];
    outline.lineWidth = line;
    [outline stroke];

    bool white = frame.color[0] > 0.94f && frame.color[1] > 0.94f && frame.color[2] > 0.94f;
    NSColor* textStroke = white ? [NSColor blackColor] : team;
    NSDictionary* nameAttrs = textAttrs(font, textStroke, [NSColor colorWithSRGBRed:0.949f green:0.933f blue:1.0f alpha:1.0f]);
    NSDictionary* hpAttrs = textAttrs(font, textStroke, [NSColor colorWithSRGBRed:0.902f green:0.882f blue:0.980f alpha:1.0f]);
    if (nameOn && healthOn) {
        [name drawAtPoint:NSMakePoint(NSMinX(tag) + pad, NSMidY(tag) - nsize.height / 2) withAttributes:nameAttrs];
        [value drawAtPoint:NSMakePoint(NSMaxX(tag) - pad - vsize.width, NSMidY(tag) - vsize.height / 2) withAttributes:hpAttrs];
    } else if (nameOn) {
        [name drawAtPoint:NSMakePoint(NSMidX(tag) - nsize.width / 2, NSMidY(tag) - nsize.height / 2) withAttributes:nameAttrs];
    } else if (healthOn) {
        [value drawAtPoint:NSMakePoint(NSMidX(tag) - vsize.width / 2, NSMidY(tag) - vsize.height / 2) withAttributes:hpAttrs];
    }
}

static void drawHealthBar(const NSRect& box, CGFloat health, CGFloat gap, CGFloat line, NSColor* team, NSColor* stroke) {
    CGFloat w = fminf(fmaxf(NSHeight(box) * 0.045f, 4.5f), 12.0f);
    CGFloat edge = fminf(line, fmaxf(1.0f, w * 0.12f));
    NSRect back = NSMakeRect(NSMinX(box) - gap - w, NSMinY(box), w, NSHeight(box));
    [barTrack() setFill];
    NSRectFill(back);

    if (health > 0) {
        NSRect fill = NSMakeRect(NSMinX(back), NSMaxY(back) - NSHeight(back) * health, w, NSHeight(back) * health);
        [team setFill];
        NSRectFill(fill);
    }

    [stroke setStroke];
    NSBezierPath* outline = [NSBezierPath bezierPathWithRect:NSInsetRect(back, edge * 0.5f, edge * 0.5f)];
    outline.lineWidth = edge;
    [outline stroke];
}

static void drawPlayer(const esp::Frame& frame, CGFloat health, NSRect box) {
    if (box.size.width < 4 || box.size.height < 10)
        return;

    const auto& cfg = config::current().esp;
    bool espOn = cfg.enabled && !config::current().chams.enabled;
    bool nameOn = espOn && cfg.playerName;
    bool hpOn = espOn && cfg.healthLabel;
    bool barOn = espOn && cfg.healthBar;
    CGFloat line = fmaxf(2.0f, NSHeight(box) * 0.008f);
    CGFloat gap = fminf(fmaxf(NSHeight(box) * 0.030f, 3.0f), 8.0f);
    NSColor* team = frameColor(frame);
    NSColor* stroke = strokeColor(team);

    if (espOn && cfg.style != "3D_Box" && config::current().boolean("esp", "box")) {
        NSBezierPath* outline = [NSBezierPath bezierPath];
        if (cfg.style == "2D_Camera") {
            CGFloat x = NSMinX(box), y = NSMinY(box), r = NSMaxX(box), b = NSMaxY(box);
            CGFloat w = NSWidth(box) * 0.25f, h = NSHeight(box) * 0.20f;
            [outline moveToPoint:NSMakePoint(x, y + h)]; [outline lineToPoint:NSMakePoint(x, y)]; [outline lineToPoint:NSMakePoint(x + w, y)];
            [outline moveToPoint:NSMakePoint(r - w, y)]; [outline lineToPoint:NSMakePoint(r, y)]; [outline lineToPoint:NSMakePoint(r, y + h)];
            [outline moveToPoint:NSMakePoint(x, b - h)]; [outline lineToPoint:NSMakePoint(x, b)]; [outline lineToPoint:NSMakePoint(x + w, b)];
            [outline moveToPoint:NSMakePoint(r - w, b)]; [outline lineToPoint:NSMakePoint(r, b)]; [outline lineToPoint:NSMakePoint(r, b - h)];
        } else {
            [outline appendBezierPathWithRect:box];
        }
        [stroke setStroke];
        outline.lineWidth = line;
        [outline stroke];
    }

    if (nameOn || hpOn)
        drawNameplate(frame, box, gap, line, team, stroke, nameOn, hpOn);
    if (barOn)
        drawHealthBar(box, health, gap, line, team, stroke);
}

extern "C" void drawFrames(NSRect bounds) {
    static std::unordered_map<std::string, CGFloat> healths;
    static auto last = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    CGFloat dt = fminf(std::chrono::duration<CGFloat>(now - last).count(), 0.1f);
    CGFloat healthMix = 1.0f - expf(-18.0f * dt);
    last = now;

    auto* client = api::current();
    if (!client)
        return;
    // snapshot the worker's latest result, then draw without holding the lock
    std::vector<esp::Frame> frames;
    {
        std::lock_guard hold(client->framesLock);
        frames = client->frames.frames;
    }

    // re-project with the current camera
    visual::State fresh{};
    if (!frames.empty() && visual::state(memory::base(), fresh)) {
        for (auto& frame : frames)
            esp::reproject(frame, fresh);
    }

    for (const auto& frame : frames) {
        if (frame.width <= 0 || frame.height <= 0 || bounds.size.width <= 0 || bounds.size.height <= 0)
            continue;

        CGFloat sx = bounds.size.width / frame.width;
        CGFloat sy = bounds.size.height / frame.height;
        NSRect box = NSMakeRect(frame.box.x * sx, frame.box.y * sy, frame.box.width * sx, frame.box.height * sy);

        const auto& cfg = config::current().esp;
        bool espOn = cfg.enabled && !config::current().chams.enabled;
        NSColor* stroke = strokeColor(frameColor(frame));
        [stroke setStroke];
        NSBezierPath* lines = [NSBezierPath bezierPath];
        lines.lineWidth = fmaxf(1.5f, NSHeight(box) * 0.006f);
        if (espOn && cfg.style == "3D_Box" && frame.box3d && config::current().boolean("esp", "box")) {
            for (int i = 0; i < 8; i++) for (int bit = 1; bit <= 4; bit *= 2) {
                if (i & bit) continue;
                auto a = frame.corners[i], b = frame.corners[i | bit];
                if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(b.x) || !std::isfinite(b.y)) continue;
                [lines moveToPoint:NSMakePoint(a.x * sx, a.y * sy)];
                [lines lineToPoint:NSMakePoint(b.x * sx, b.y * sy)];
            }
        }
        if (espOn && config::current().boolean("esp", "skeleton")) for (const auto& bone : frame.bones) {
            [lines moveToPoint:NSMakePoint(bone.first.x * sx, bone.first.y * sy)];
            [lines lineToPoint:NSMakePoint(bone.second.x * sx, bone.second.y * sy)];
        }
        if (espOn && config::current().boolean("esp", "tracers") && frame.hasTracer) {
            [lines moveToPoint:NSMakePoint(frame.tracer[0].x * sx, frame.tracer[0].y * sy)];
            [lines lineToPoint:NSMakePoint(frame.tracer[1].x * sx, frame.tracer[1].y * sy)];
        }
        [lines stroke];

        if (!frame.visible)
            continue;

        if (espOn && frame.hasHead && config::current().boolean("esp", "head_dot")) {
            CGFloat r = fminf(fmaxf(frame.headRadius * sx * 0.45f, 2.5f), 8.0f);
            NSRect dot = NSMakeRect(frame.head.x * sx - r, frame.head.y * sy - r, r * 2, r * 2);
            NSBezierPath* circle = [NSBezierPath bezierPathWithOvalInRect:dot];
            [stroke setFill];
            [circle fill];
            [[NSColor colorWithWhite:0 alpha:0.6] setStroke];
            circle.lineWidth = 1;
            [circle stroke];
        }

        CGFloat health = 0.0f;
        if (std::isfinite(frame.health) && std::isfinite(frame.maxHealth) && frame.maxHealth > 0.0f)
            health = fminf(fmaxf(frame.health / frame.maxHealth, 0.0f), 1.0f);

        auto [it, added] = healths.try_emplace(frame.name, health);
        if (!added)
            it->second += (health - it->second) * healthMix;

        drawPlayer(frame, it->second, box);
    }

    if (frames.empty())
        healths.clear();
}
