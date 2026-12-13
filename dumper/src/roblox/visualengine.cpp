#include "dm.hpp"
#include <ApplicationServices/ApplicationServices.h>
#include <cmath>
#include <array>
#include <thread>
#include <iostream>
#include <algorithm>

namespace visualengine {

static float screenWidth = 0;
static float screenHeight = 0;

float width() {
    return screenWidth;
}

float height() {
    return screenHeight;
}

static float dot(const float* a, const float* b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static bool matrix(const float* m, float aspect) {
    for (int i = 0; i < 16; ++i) {
        if (!std::isfinite(m[i]))
            return false;
    }

    float x = std::sqrt(dot(m, m));
    float y = std::sqrt(dot(m + 4, m + 4));
    float w = std::sqrt(dot(m + 12, m + 12));
    if (x < 0.05f || y < 0.05f || x > 100 || y > 100)
        return false;
    if (std::abs(w - 1) > 0.002f || std::abs(y / x - aspect) > 0.005f)
        return false;
    if (std::abs(dot(m, m + 4)) > 0.002f * x * y)
        return false;
    if (std::abs(dot(m, m + 12)) > 0.002f * x || std::abs(dot(m + 4, m + 12)) > 0.002f * y)
        return false;

    return std::abs(m[8]) < 0.0001f && std::abs(m[9]) < 0.0001f && std::abs(m[10]) < 0.0001f && std::abs(m[11] - 0.1f) < 0.001f;
}

static bool projection(const float* m, float aspect) {
    if (!matrix(m, aspect))
        return false;
    for (int i : {1, 2, 3, 4, 6, 7, 12, 13, 15}) {
        if (std::abs(m[i]) > 0.0001f)
            return false;
    }

    return std::abs(m[14] + 1) < 0.0001f;
}

static std::array<float, 2> windowSize() {
    std::array<float, 2> out{};
    auto windows = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
    if (!windows)
        return out;

    for (CFIndex i = 0; i < CFArrayGetCount(windows); ++i) {
        auto info = static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(windows, i));
        auto owner = static_cast<CFNumberRef>(CFDictionaryGetValue(info, kCGWindowOwnerPID));
        int pid = 0;
        if (!owner || !CFNumberGetValue(owner, kCFNumberIntType, &pid) || pid != memory::pid)
            continue;
        auto bounds = static_cast<CFDictionaryRef>(CFDictionaryGetValue(info, kCGWindowBounds));
        CGRect rect;
        if (bounds && CGRectMakeWithDictionaryRepresentation(bounds, &rect)) {
            if (rect.size.width * rect.size.height > out[0] * out[1])
                out = {static_cast<float>(rect.size.width), static_cast<float>(rect.size.height)};
        }
    }
    CFRelease(windows);

    return out;
}

void scan() {
    auto window = windowSize();
    auto renderView = dump::pointer(dump::engine, dump::view, 0x2000);

    std::vector<Pair> found;
    std::array<float, 0x2000 / sizeof(float)> data{};

    if (!memory::read(dump::engine, data.data(), sizeof(data)))
        dump::couldntFind();

    for (size_t i = 0; i + 2 <= data.size(); ++i) {
        float w = data[i], h = data[i + 1];
        if (!std::isfinite(w) || !std::isfinite(h))
            continue;
        if (w < 320 || h < 200 || w > 16384 || h > 16384)
            continue;
        if (std::floor(w) != w || std::floor(h) != h)
            continue;
        if (dump::width && dump::height && (w != dump::width || h != dump::height))
            continue;

        for (size_t j = 16; j + 16 <= data.size(); ++j) {
            if (projection(data.data() + j - 16, w / h) && matrix(data.data() + j, w / h)) {
                found.push_back({i * 4, j * 4, w, h});
                break;
            }
        }
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    std::vector<Pair> stable;

    for (auto pair : found) {
        float m[16], size[2];
        if (!memory::read(dump::engine + pair.matrix, m, sizeof(m)))
            continue;
        if (!memory::read(dump::engine + pair.dimensions, size, sizeof(size)))
            continue;
        if (size[0] == pair.width && size[1] == pair.height && matrix(m, size[0] / size[1]))
            stable.push_back(pair);
    }

    if (stable.size() > 1 && !dump::width) {
        std::vector<Pair> visible;
        for (auto pair : stable) {
            for (float scale : {1.0f, 2.0f}) {
                float title = window[1] - pair.height / scale;
                if (std::abs(pair.width / scale - window[0]) < 1 && title >= 0 && title <= 80) {
                    visible.push_back(pair);
                    break;
                }
            }
        }
        if (!visible.empty())
            stable = visible;
    }

    if (stable.size() != 1) {
        dump::couldntFind();
    }

    screenWidth = stable.front().width;
    screenHeight = stable.front().height;

    dump::add("VisualEngine::Dimensions", stable.front().dimensions);
    dump::add("VisualEngine::RenderView", renderView);
    dump::add("VisualEngine::ViewMatrix", stable.front().matrix);
}

}
