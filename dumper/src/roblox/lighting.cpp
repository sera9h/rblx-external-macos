#include "dm.hpp"
#include <cmath>

namespace lighting {

using uptr = uintptr_t;

static bool same(dump::Vec3 value, dump::Vec3 wanted, float range) {
    return std::abs(value.x - wanted.x) <= range && std::abs(value.y - wanted.y) <= range && std::abs(value.z - wanted.z) <= range;
}

static bool nearby(uptr inst, uptr start, float wanted, float range) {
    for (uptr off = start; off < start + 0x40; off += sizeof(float)) {
        float value = 0;
        if (memory::read(inst + off, &value, sizeof(value)) && std::isfinite(value) && std::abs(value - wanted) <= range)
            return true;
    }

    return false;
}

static uptr number(uptr inst, const std::string& name, float wanted, float range = 0.001f) {
    std::vector<uptr> found;
    for (auto off : arch::fields(name, "Lighting", inst)) {
        float value = 0;
        if (memory::read(inst + off, &value, sizeof(value)) && std::isfinite(value) && std::abs(value - wanted) <= range)
            found.push_back(off);
    }

    if (found.empty()) {
        for (uptr off = 0; off < 0x1000; off += sizeof(float)) {
            float value = 0;
            if (memory::read(inst + off, &value, sizeof(value)) && std::isfinite(value) && std::abs(value - wanted) <= range)
                found.push_back(off);
        }
    }

    if (name == "Brightness" && found.size() > 1) {
        std::vector<uptr> matches;
        for (auto off : found) {
            if (nearby(inst, off, 2.13f, 0.01f) && nearby(inst, off, 722.1f, 0.1f) && nearby(inst, off, 100000.f, 0.1f))
                matches.push_back(off);
        }
        found = std::move(matches);
    }

    return dump::one(found);
}

static uptr color(uptr inst, const std::string& name, dump::Vec3 wanted) {
    std::vector<uptr> found;
    for (auto off : arch::fields(name, "Lighting", inst)) {
        dump::Vec3 value{};
        if (memory::read(inst + off, &value, sizeof(value)) && same(value, wanted, 0.01f))
            found.push_back(off);
    }

    if (found.empty()) {
        for (uptr off = 0; off + sizeof(wanted) <= 0x1000; off += sizeof(float)) {
            dump::Vec3 value{};
            if (memory::read(inst + off, &value, sizeof(value)) && same(value, wanted, 0.01f))
                found.push_back(off);
        }
    }

    return dump::one(found);
}

static uptr value(uptr inst, float wanted) {
    std::vector<uptr> found;
    for (uptr off = 0; off + sizeof(float) <= 0x1000; off += sizeof(float)) {
        float got = 0;
        if (memory::read(inst + off, &got, sizeof(got)) && std::isfinite(got) && std::abs(got - wanted) <= 0.001f)
            found.push_back(off);
    }

    return dump::one(found);
}

static std::vector<uptr> vectors(uptr inst, dump::Vec3 wanted, float range = 0.01f) {
    std::vector<uptr> found;
    for (uptr off = 0; off + sizeof(wanted) <= 0x1000; off += sizeof(float)) {
        dump::Vec3 value{};
        if (memory::read(inst + off, &value, sizeof(value)) && same(value, wanted, range))
            found.push_back(off);
    }

    return found;
}

void scan() {
    auto inst = services::LightingService();
    if (!memory::valid(inst))
        dump::couldntFind();

    auto air = instance::findFirstChild(inst, "Atmosphere");
    auto skyInst = instance::findFirstChild(inst, "Sky");
    if (!memory::valid(air) || !memory::valid(skyInst))
        dump::couldntFind();

    auto clockTime = number(inst, "ClockTime", -0.00897f, 0.0001f);
    auto brightness = number(inst, "Brightness", 2.54f, 0.01f);
    auto ambient = color(inst, "Ambient", {0.541f, 0.541f, 0.541f});
    auto outdoor = color(inst, "OutdoorAmbient", {0.502f, 0.502f, 0.502f});
    auto exposure = number(inst, "ExposureCompensation", 2.13f, 0.01f);
    auto fogStart = number(inst, "FogStart", 722.1f, 0.1f);
    auto fogEnd = number(inst, "FogEnd", 100000.f, 0.1f);
    auto softness = dump::one(arch::fields("ShadowSoftness", "Lighting", inst));
    auto shadows = dump::one(arch::fields("GlobalShadows", "Lighting", inst));
    auto atmosphere = dump::pointer(inst, air);
    auto sky = dump::pointer(inst, skyInst);
    auto density = value(air, 0.315f);
    auto glare = value(air, 0.125f);
    auto haze = value(air, 0.372f);
    auto offset = value(air, 0.243f);

    auto moon = dump::one(vectors(inst, {-0.0151139f, 0.026178f, 0.999543f}));
    auto directions = vectors(inst, {0.0151139f, -0.026178f, 0.999543f});
    auto sun = moon - sizeof(dump::Vec3);
    std::vector<uptr> light;
    bool sunFound = false;
    for (auto off : directions) {
        if (off == sun)
            sunFound = true;
        else if (off < sun)
            light.push_back(off);
    }
    if (!sunFound)
        dump::couldntFind();
    auto lightDirection = dump::one(light);
    auto source = sun - sizeof(uint32_t);

    auto gradients = vectors(inst, {1, 1, 1}, 0);
    std::vector<uptr> top;
    std::vector<uptr> bottom;
    for (auto off : gradients) {
        if (off < lightDirection && off + sizeof(dump::Vec3) < lightDirection)
            top.push_back(off);
        if (off == moon + sizeof(dump::Vec3))
            bottom.push_back(off);
    }
    auto gradientTop = dump::one(top);
    auto gradientBottom = dump::one(bottom);
    auto lightColor = gradientTop + sizeof(dump::Vec3);
    dump::Vec3 lightValue{};
    if (!memory::read(inst + lightColor, &lightValue, sizeof(lightValue)) || !same(lightValue, {0.75f, 0.75f, 0.75f}, 0.01f) || lightColor + sizeof(lightValue) != lightDirection)
        dump::couldntFind();

    dump::add("Atmosphere::Density", density);
    dump::add("Atmosphere::Glare", glare);
    dump::add("Atmosphere::Haze", haze);
    dump::add("Atmosphere::Offset", offset);
    dump::add("Lighting::Ambient", ambient);
    dump::add("Lighting::Atmosphere", atmosphere);
    dump::add("Lighting::Brightness", brightness);
    dump::add("Lighting::ClockTime", clockTime);
    dump::add("Lighting::ExposureCompensation", exposure);
    dump::add("Lighting::FogEnd", fogEnd);
    dump::add("Lighting::FogStart", fogStart);
    dump::add("Lighting::GlobalShadows", shadows);
    dump::add("Lighting::GradientBottom", gradientBottom);
    dump::add("Lighting::GradientTop", gradientTop);
    dump::add("Lighting::LightColor", lightColor);
    dump::add("Lighting::LightDirection", lightDirection);
    dump::add("Lighting::MoonPosition", moon);
    dump::add("Lighting::OutdoorAmbient", outdoor);
    dump::add("Lighting::Sky", sky);
    dump::add("Lighting::ShadowSoftness", softness);
    dump::add("Lighting::Source", source);
    dump::add("Lighting::SunPosition", sun);
}

}
