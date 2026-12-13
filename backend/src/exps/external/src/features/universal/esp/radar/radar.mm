#import <Cocoa/Cocoa.h>
#include "dm.hpp"
#include <cmath>
#include <array>
#include <vector>
#include <chrono>
#include <algorithm>
#include <limits>

extern "C" float frameWidth(void);
extern "C" float frameHeight(void);

static NSRect panelPos = NSZeroRect;
static NSRect bounds0 = NSZeroRect;
static bool moving = false;
static bool moved = false;
static bool right = true;
static bool bottom = false;
static float dist = 0;
static auto panelTime = std::chrono::steady_clock::now();

static float panelSize(NSRect bounds) {
    float width = frameWidth();
    if (width <= 0)
        return 0;
    const auto& cfg = config::current().radar;
    float sizePx = (cfg.size > 0 ? cfg.size : 150.0f) * bounds.size.width / width;
    float cap = static_cast<float>(std::min(bounds.size.width, bounds.size.height) * 0.78);
    return std::clamp(sizePx, std::min(80.f, cap), cap);
}

static NSRect panelRect(NSRect bounds, float sizePx) {
    if (radar::orbit()) {
        float size = std::min<float>(std::min(bounds.size.width, bounds.size.height) * 0.65f, sizePx * 2.5f);
        return NSMakeRect(NSMidX(bounds) - size * 0.5, NSMidY(bounds) - size * 0.5, size, size);
    }
    float x = right ? NSMaxX(bounds) - sizePx - 12 : NSMinX(bounds) + 12;
    float y = bottom ? NSMaxY(bounds) - sizePx - 12 : NSMinY(bounds) + 12;
    return NSMakeRect(x, y, sizePx, sizePx);
}

extern "C" NSRect radarPanel(NSRect bounds) {
    float sizePx = panelSize(bounds);
    if (sizePx <= 0)
        return NSZeroRect;
    auto target = panelRect(bounds, sizePx);
    auto now = std::chrono::steady_clock::now();
    float dt = std::clamp(std::chrono::duration<float>(now - panelTime).count(), 0.0f, 0.1f);
    panelTime = now;
    if (NSIsEmptyRect(panelPos))
        panelPos = target;
    if (!moving) {
        float mix = 1.0f - std::exp(-14.0f * dt);
        panelPos.origin.x += (target.origin.x - panelPos.origin.x) * mix;
        panelPos.origin.y += (target.origin.y - panelPos.origin.y) * mix;
        panelPos.size.width += (target.size.width - panelPos.size.width) * mix;
        panelPos.size.height += (target.size.height - panelPos.size.height) * mix;
    }
    bounds0 = bounds;
    return panelPos;
}

extern "C" bool radarContainsPoint(NSRect bounds, NSPoint point) {
    if (!config::current().radar.enabled)
        return false;
    NSRect panel = radarPanel(bounds);
    if (config::current().text("radar", "shape") == "Circle")
        return [[NSBezierPath bezierPathWithOvalInRect:panel] containsPoint:point];
    return NSPointInRect(point, panel);
}

extern "C" void radarPinch(CGFloat magnification) {
    if (!config::current().radar.enabled)
        return;
    radar::pinch(static_cast<float>(magnification));
}

extern "C" void radarScrollZoom(CGFloat deltaY) {
    if (!config::current().radar.enabled || deltaY == 0)
        return;
    radar::pinch(static_cast<float>(deltaY) * 0.01f);
}

extern "C" void radarMouseDown(NSRect bounds, NSPoint point) {
    if (!config::current().radar.enabled)
        return;

    if (radar::orbit()) {
        if (!radarContainsPoint(bounds, point)) {
            radar::setOrbit(false);
            return;
        }
        radar::setDragging(true);
        return;
    }

    if (radarContainsPoint(bounds, point)) {
        moving = true;
        moved = false;
        dist = 0;
    }
}

extern "C" void radarMouseDragged(CGFloat dx, CGFloat dy) {
    if (!config::current().radar.enabled)
        return;
    if (moving) {
        dist += std::hypot(dx, dy);
        moved = dist > 4;
        if (moved) {
            panelPos.origin.x = std::clamp<CGFloat>(panelPos.origin.x + dx, NSMinX(bounds0), NSMaxX(bounds0) - panelPos.size.width);
            panelPos.origin.y = std::clamp<CGFloat>(panelPos.origin.y + dy, NSMinY(bounds0), NSMaxY(bounds0) - panelPos.size.height);
        }
    } else if (radar::orbit() && radar::isDragging()) {
        radar::drag(static_cast<float>(dx), static_cast<float>(dy));
    }
}

extern "C" void radarMouseUp(void) {
    if (moving) {
        moving = false;
        if (moved) {
            right = NSMidX(panelPos) >= NSMidX(bounds0);
            bottom = NSMidY(panelPos) >= NSMidY(bounds0);
        } else {
            radar::setOrbit(true);
        }
    }
    radar::setDragging(false);
}

struct Vert {
    float x, y, z;
};

static uint8_t shadeFace(Vert a, Vert b, Vert c) {
    float ex1 = b.x - a.x, ey1 = b.y - a.y, ez1 = b.z - a.z;
    float ex2 = c.x - a.x, ey2 = c.y - a.y, ez2 = c.z - a.z;
    float nx = ey1 * ez2 - ez1 * ey2;
    float ny = ez1 * ex2 - ex1 * ez2;
    float nz = ex1 * ey2 - ey1 * ex2;
    float len = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (len < 1e-8f)
        return 90;
    nx /= len;
    ny /= len;
    nz /= len;
    float lit = nx * 0.40f - ny * 0.85f - nz * 0.35f;
    if (lit < 0.0f)
        lit *= 0.25f;
    float t = std::clamp(0.28f + 0.72f * lit, 0.22f, 1.0f);
    return static_cast<uint8_t>(t * 255.0f + 0.5f);
}

static void triangle(std::vector<float>& zbuf, std::vector<uint8_t>& shade, std::vector<std::array<float, 3>>& tint, int w, int h, Vert a, Vert b, Vert c, uint8_t s, const float* color) {
    float minx = std::floor(std::min({a.x, b.x, c.x}));
    float maxx = std::ceil(std::max({a.x, b.x, c.x}));
    float miny = std::floor(std::min({a.y, b.y, c.y}));
    float maxy = std::ceil(std::max({a.y, b.y, c.y}));
    if (!std::isfinite(minx) || !std::isfinite(maxx) || !std::isfinite(miny) || !std::isfinite(maxy) || maxx < 0 || maxy < 0 || minx >= w || miny >= h)
        return;
    int x0 = static_cast<int>(std::clamp(minx, 0.0f, static_cast<float>(w - 1)));
    int x1 = static_cast<int>(std::clamp(maxx, 0.0f, static_cast<float>(w - 1)));
    int y0 = static_cast<int>(std::clamp(miny, 0.0f, static_cast<float>(h - 1)));
    int y1 = static_cast<int>(std::clamp(maxy, 0.0f, static_cast<float>(h - 1)));

    float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::abs(area) < 1e-6f)
        return;
    float inv = 1.0f / area;

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float px = x + 0.5f;
            float py = y + 0.5f;
            float w0 = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) * inv;
            float w1 = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) * inv;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f)
                continue;
            float z = w0 * a.z + w1 * b.z + w2 * c.z;
            size_t i = (size_t)y * (size_t)w + (size_t)x;
            if (z < zbuf[i] - 0.001f) {
                zbuf[i] = z;
                shade[i] = s;
                tint[i] = {color[0], color[1], color[2]};
            }
        }
    }
}

static void quad(std::vector<float>& zbuf, std::vector<uint8_t>& shade, std::vector<std::array<float, 3>>& tint, int w, int h, Vert v0, Vert v1, Vert v2, Vert v3, const float* color) {
    uint8_t s = shadeFace(v0, v1, v2);
    triangle(zbuf, shade, tint, w, h, v0, v1, v2, s, color);
    triangle(zbuf, shade, tint, w, h, v0, v2, v3, s, color);
}

extern "C" void drawRadar(NSRect bounds) {
    if (!config::current().radar.enabled)
        return;

    radar::Snapshot snap;
    {
        auto* client = api::current();
        if (!client)
            return;
        std::lock_guard hold(client->radarLock);
        snap = client->radar;
    }

    if (frameWidth() <= 0)
        return;

    NSRect panel = radarPanel(bounds);
    if (NSIsEmptyRect(panel))
        return;

    NSPoint center = NSMakePoint(NSMidX(panel), NSMidY(panel));
    float half = panel.size.width * 0.5f;
    float scale = half - 2.0f;
    NSRect clip = NSInsetRect(panel, 1, 1);

    if (snap.orbiting) {
        [[NSColor colorWithWhite:0 alpha:0.30] setFill];
        NSRectFill(bounds);
    }

    bool circle = config::current().text("radar", "shape") == "Circle";
    NSBezierPath* plate = circle ? [NSBezierPath bezierPathWithOvalInRect:panel] : [NSBezierPath bezierPathWithRect:panel];
    [[NSColor blackColor] setFill];
    [plate fill];

    const int bw = std::max(1, (int)std::lround(panel.size.width));
    const int bh = std::max(1, (int)std::lround(panel.size.height));
    const float ox = (float)panel.origin.x;
    const float oy = (float)panel.origin.y;

    std::vector<float> zbuf((size_t)bw * (size_t)bh, std::numeric_limits<float>::infinity());
    std::vector<uint8_t> shade((size_t)bw * (size_t)bh, 0);
    std::vector<std::array<float, 3>> tint((size_t)bw * (size_t)bh, {0.2f, 0.22f, 0.25f});

    static constexpr int kFaces[6][4] = {
        {0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4},
        {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5},
    };

    auto toVert = [&](const radar::Box& box, int i) -> Vert {
        return {
            static_cast<float>((center.x + box.corners[i].x * scale) - ox),
            static_cast<float>((center.y + box.corners[i].y * scale) - oy),
            box.cornerDepth[i],
        };
    };

    for (const auto& box : snap.boxes) {
        if (!box.onRadar || (!snap.orbiting && box.roof))
            continue;

        if (snap.orbiting) {
            for (const auto& face : kFaces) {
                if (!box.cornerOk[face[0]] || !box.cornerOk[face[1]] || !box.cornerOk[face[2]] || !box.cornerOk[face[3]])
                    continue;
                quad(zbuf, shade, tint, bw, bh, toVert(box, face[0]), toVert(box, face[1]), toVert(box, face[2]), toVert(box, face[3]), box.color);
            }
        } else if (box.cornerOk[0] && box.cornerOk[1] && box.cornerOk[2] && box.cornerOk[3]) {
            auto v0 = toVert(box, 0), v1 = toVert(box, 1), v2 = toVert(box, 2), v3 = toVert(box, 3);
            triangle(zbuf, shade, tint, bw, bh, v0, v1, v2, 255, box.color);
            triangle(zbuf, shade, tint, bw, bh, v0, v2, v3, 255, box.color);
        }
    }

    std::vector<float> pDepth((size_t)bw * (size_t)bh, std::numeric_limits<float>::infinity());
    std::vector<uint8_t> pShade((size_t)bw * (size_t)bh, 0);
    std::vector<std::array<float, 3>> pTint((size_t)bw * (size_t)bh);
    std::vector<std::array<float, 3>> pTeam((size_t)bw * (size_t)bh);
    std::vector<float> tDepth((size_t)bw * (size_t)bh, std::numeric_limits<float>::infinity());
    std::vector<uint8_t> tShade((size_t)bw * (size_t)bh, 0);
    if (config::current().text("radar", "target_display") == "3D_Parts") {
        for (const auto& box : snap.players) {
            if (snap.orbiting) {
                for (const auto& face : kFaces) {
                    if (box.cornerOk[face[0]] && box.cornerOk[face[1]] && box.cornerOk[face[2]] && box.cornerOk[face[3]]) {
                        quad(pDepth, pShade, pTint, bw, bh, toVert(box, face[0]), toVert(box, face[1]), toVert(box, face[2]), toVert(box, face[3]), box.color);
                        quad(tDepth, tShade, pTeam, bw, bh, toVert(box, face[0]), toVert(box, face[1]), toVert(box, face[2]), toVert(box, face[3]), box.team);
                    }
                }
            } else if (box.cornerOk[2] && box.cornerOk[3] && box.cornerOk[7] && box.cornerOk[6]) {
                auto a = toVert(box, 2), b = toVert(box, 3), c = toVert(box, 7), d = toVert(box, 6);
                triangle(pDepth, pShade, pTint, bw, bh, a, b, c, 255, box.color);
                triangle(pDepth, pShade, pTint, bw, bh, a, c, d, 255, box.color);
                triangle(tDepth, tShade, pTeam, bw, bh, a, b, c, 255, box.team);
                triangle(tDepth, tShade, pTeam, bw, bh, a, c, d, 255, box.team);
            }
        }
    }

    std::vector<float> rDepth((size_t)bw * (size_t)bh, std::numeric_limits<float>::infinity());
    std::vector<uint8_t> rShade((size_t)bw * (size_t)bh, 0);
    std::vector<std::array<float, 3>> rTint((size_t)bw * (size_t)bh);
    std::vector<float> fDepth((size_t)bw * (size_t)bh, std::numeric_limits<float>::infinity());
    std::vector<uint8_t> fShade((size_t)bw * (size_t)bh, 0);
    std::vector<std::array<float, 3>> fTint((size_t)bw * (size_t)bh);
    if (!snap.orbiting) {
        for (const auto& box : snap.boxes) {
            if (!box.roof || !box.cornerOk[0] || !box.cornerOk[1] || !box.cornerOk[2] || !box.cornerOk[3])
                continue;
            auto a = toVert(box, 0), b = toVert(box, 1), c = toVert(box, 2), d = toVert(box, 3);
            triangle(rDepth, rShade, rTint, bw, bh, a, b, c, 255, box.color);
            triangle(rDepth, rShade, rTint, bw, bh, a, c, d, 255, box.color);
            if (box.fade) {
                triangle(fDepth, fShade, fTint, bw, bh, a, b, c, 255, box.color);
                triangle(fDepth, fShade, fTint, bw, bh, a, c, d, 255, box.color);
            }
        }
    }

    NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:bw pixelsHigh:bh bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:bw * 4 bitsPerPixel:32];
    unsigned char* px = [rep bitmapData];
    if (px) {
        float alpha = 1.0f;
        static std::vector<float> roofFade;
        static int lastW = 0, lastH = 0;
        static auto fadeTime = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        float dt = std::clamp(std::chrono::duration<float>(now - fadeTime).count(), 0.0f, 0.1f);
        fadeTime = now;
        if (lastW != bw || lastH != bh) {
            roofFade.assign((size_t)bw * (size_t)bh, 0.0f);
            lastW = bw;
            lastH = bh;
        }
        float fadeMix = 1.0f - std::exp(-12.0f * dt);
        auto lit = [&](int x, int y) -> bool {
            if (x < 0 || y < 0 || x >= bw || y >= bh)
                return false;
            return shade[(size_t)y * (size_t)bw + (size_t)x] != 0;
        };
        for (int y = 0; y < bh; ++y) {
            for (int x = 0; x < bw; ++x) {
                size_t i = (size_t)y * (size_t)bw + (size_t)x;
                size_t o = i * 4;
                if (!shade[i] && !rShade[i] && !pShade[i]) {
                    px[o] = px[o + 1] = px[o + 2] = 0;
                    px[o + 3] = 0;
                    continue;
                }
                bool edge = !lit(x - 1, y) || !lit(x + 1, y) || !lit(x, y - 1) || !lit(x, y + 1);
                float light = edge ? 0.48f : 0.72f + (shade[i] / 255.0f) * 0.28f;
                bool roof = rShade[i] && rDepth[i] < zbuf[i];
                bool fade = roof && fShade[i] && std::abs(fDepth[i] - rDepth[i]) < 0.001f;
                roofFade[i] += ((fade ? 1.0f : 0.0f) - roofFade[i]) * fadeMix;
                float rAlpha = roof && config::current().radar.setRoofOpacity ? 1.0f - (1.0f - config::current().radar.roofOpacity / 100.0f) * roofFade[i] : (roof ? 1.0f : 0.0f);
                float bAlpha = shade[i] ? alpha : 0.0f;
                float opacity = rAlpha + bAlpha * (1.0f - rAlpha);
                for (int c = 0; c < 3; ++c) {
                    float color = opacity > 0 ? (rTint[i][c] * rAlpha + tint[i][c] * light * bAlpha * (1.0f - rAlpha)) / opacity : 0;
                    px[o + c] = static_cast<uint8_t>(std::clamp(color * 255.0f, 0.0f, 255.0f));
                }
                px[o + 3] = static_cast<uint8_t>(opacity * 255.0f + 0.5f);
            }
        }

        for (int y = 0; y < bh; ++y) {
            for (int x = 0; x < bw; ++x) {
                size_t i = (size_t)y * (size_t)bw + (size_t)x;
                size_t o = i * 4;
                if (pShade[i]) {
                    for (int c = 0; c < 3; ++c)
                        px[o + c] = static_cast<uint8_t>(std::clamp(pTint[i][c] * 0.85f + pTeam[i][c] * 0.15f, 0.0f, 1.0f) * 255.0f);
                    px[o + 3] = 255;
                    continue;
                }
                float glow = 0;
                size_t near = 0;
                for (int dy = -4; dy <= 4; ++dy) {
                    for (int dx = -4; dx <= 4; ++dx) {
                        int nx = x + dx, ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= bw || ny >= bh)
                            continue;
                        size_t n = (size_t)ny * (size_t)bw + (size_t)nx;
                        float value = pShade[n] ? std::max(0.0f, 0.55f - std::sqrt(float(dx * dx + dy * dy)) * 0.1f) : 0;
                        if (value > glow) { glow = value; near = n; }
                    }
                }
                if (glow > 0 && config::current().radar.playerGlow) {
                    for (int c = 0; c < 3; ++c)
                        px[o + c] = static_cast<uint8_t>(px[o + c] * (1.0f - glow) + pTeam[near][c] * 255.0f * glow);
                    px[o + 3] = std::max<uint8_t>(px[o + 3], static_cast<uint8_t>(glow * 255.0f));
                }
            }
        }

        [NSGraphicsContext saveGraphicsState];
        NSRectClip(clip);
        if (circle)
            [[NSBezierPath bezierPathWithOvalInRect:clip] addClip];
        [rep drawInRect:panel fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1.0 respectFlipped:YES hints:nil];

        for (const auto& blip : snap.blips) {
            if (!blip.onRadar || config::current().text("radar", "target_display") != "2D_Dot")
                continue;
            NSPoint p = NSMakePoint(center.x + blip.at.x * scale, center.y + blip.at.y * scale);
            if (!NSPointInRect(p, clip))
                continue;
            float stem = blip.height * 14.0f;
            NSBezierPath* line = [NSBezierPath bezierPath];
            [line moveToPoint:p];
            [line lineToPoint:NSMakePoint(p.x, p.y - stem)];
            line.lineWidth = 1.5f;
            [[NSColor colorWithSRGBRed:blip.color[0] green:blip.color[1] blue:blip.color[2] alpha:0.8] setStroke];
            [line stroke];

            float r = blip.local ? 4.5f : 3.8f;
            NSBezierPath* ring = [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(p.x - r - 1.5f, p.y - r - 1.5f, (r + 1.5f) * 2, (r + 1.5f) * 2)];
            [[NSColor colorWithWhite:0 alpha:0.85] setFill];
            [ring fill];
            NSBezierPath* path = [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(p.x - r, p.y - r, r * 2, r * 2)];
            [[NSColor colorWithSRGBRed:blip.color[0] green:blip.color[1] blue:blip.color[2] alpha:1.0] setFill];
            [path fill];
            [[NSColor colorWithWhite:1 alpha:0.85] setStroke];
            path.lineWidth = 0.8f;
            [path stroke];
        }
        [NSGraphicsContext restoreGraphicsState];
    }

}
