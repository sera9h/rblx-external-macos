#include "dm.hpp"
#include <vector>
#include <thread>
#include <chrono>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace chams {

using uptr = uintptr_t;

static std::mutex mx;
static std::unordered_map<uptr, Layer> layers;
static std::unordered_map<uptr, uint32_t> eb;
static std::unordered_map<uptr, std::vector<uptr>> byEnt;
static std::unordered_set<uptr> seen;
static uint8_t occ0 = 0;
static bool occHas = false;

static constexpr size_t max = 256;
static uint32_t q(uint32_t v) {
    if (v == 0 || v == 2)
        return v;
    return 2;
}

static bool ok(uptr p) {
    return memory::valid(p);
}

static void setOcc(bool on) {
    uptr addr = memory::base() + Offsets::FastCluster::OcclusionFlag;
    if (!memory::valid(addr))
        return;
    if (on) {
        if (!occHas) {
            occ0 = memory::read<uint8_t>(addr);
            occHas = true;
        }
        memory::write<uint8_t>(addr, static_cast<uint8_t>(occ0 | 1));
    } else if (occHas) {
        memory::write<uint8_t>(addr, occ0);
        occHas = false;
    }
}

static void walk(uptr inst, std::vector<uptr>& out, int depth = 0) {
    if (!ok(inst) || depth > 12)
        return;
    auto cls = instance::className(inst);
    if (basepart::isaBasePart(cls))
        out.push_back(inst);
    if (cls == "Model" || cls == "Folder" || cls == "Accessory" || cls == "Hat" || cls == "Tool" || cls == "LayeredClothing" || cls == "MeshPart" || depth == 0 || cls.find("Accessory") != std::string::npos || cls.find("Wrap") != std::string::npos) {
        for (auto child : instance::children(inst))
            walk(child, out, depth + 1);
    } else if (depth < 3) {
        for (auto child : instance::children(inst))
            walk(child, out, depth + 1);
    }
}

static bool eq(uptr vt, uptr base, uptr rva) {
    return rva && vt == base + rva;
}

static bool valid(uptr entity, uptr base) {
    if (!ok(entity) || !base)
        return false;
    uptr vt = memory::read<uptr>(entity);
    if (!eq(vt, base, Offsets::FastClusterEntity::VTableRva) && !eq(vt, base, Offsets::FastClusterEntity::RenderEntityVTableRva) && !eq(vt, base, Offsets::FastCluster::MeshEntityVTableRva))
        return false;

    uptr arr = memory::read<uptr>(entity + Offsets::FastClusterEntity::TechniqueArrayPtr);
    if (!ok(arr))
        return false;
    uptr begin = memory::read<uptr>(arr + Offsets::TechniqueArray::BeginOffset);
    uptr end = memory::read<uptr>(arr + Offsets::TechniqueArray::EndOffset);
    if (!ok(begin) || !ok(end) || end <= begin)
        return false;
    size_t bytes = end - begin;
    if (bytes > 64 * 1024)
        return false;
    size_t count = bytes / Offsets::MaterialLayer::Stride;
    return count > 0 && count <= max;
}

static uptr cluster(uptr node, uptr base) {
    if (!ok(node) || !base)
        return 0;
    uptr vt = memory::read<uptr>(node);
    if (!ok(vt))
        return 0;
    if (eq(vt, base, Offsets::FastCluster::VTableRva))
        return node;
    if (eq(vt, base, Offsets::FastCluster::VTableRvaSub) && node >= 0x90) {
        uptr maybe = node - 0x90;
        uptr root = memory::read<uptr>(maybe);
        if (eq(root, base, Offsets::FastCluster::VTableRva))
            return maybe;
        return node;
    }

    if (eq(vt, base, Offsets::FastClusterBinding::VTableRva)) {
        uptr owner = memory::read<uptr>(node + Offsets::FastClusterBinding::Owner);
        if (ok(owner)) {
            uptr ovt = memory::read<uptr>(owner);
            if (eq(ovt, base, Offsets::FastCluster::VTableRva))
                return owner;
        }
        for (int off = 0; off <= 0x200; off += 8) {
            uptr p = memory::read<uptr>(node + off);
            if (!ok(p))
                continue;
            uptr pvt = memory::read<uptr>(p);
            if (eq(pvt, base, Offsets::FastCluster::VTableRva))
                return p;
        }
    }
    return 0;
}

static void find(uptr cluster, uptr base, std::unordered_set<uptr>& out) {
    if (!ok(cluster))
        return;
    for (int off = 0; off <= 0x3f0; off += 8) {
        uptr b = memory::read<uptr>(cluster + off);
        uptr e = memory::read<uptr>(cluster + off + 8);
        if (!ok(b) || !ok(e) || e <= b || ((e - b) & 7))
            continue;
        size_t count = (e - b) / 8;
        if (count < 1 || count > 4096)
            continue;

        bool found = false;
        size_t checks = std::min(count, size_t{8});
        for (size_t k = 0; k < checks; ++k) {
            uptr ent = memory::read<uptr>(b + k * 8);
            if (!ok(ent))
                continue;
            uptr vt = memory::read<uptr>(ent);
            if (eq(vt, base, Offsets::FastClusterEntity::VTableRva) || eq(vt, base, Offsets::FastClusterEntity::RenderEntityVTableRva) || eq(vt, base, Offsets::FastCluster::MeshEntityVTableRva)) {
                found = true;
                break;
            }
        }
        if (!found)
            continue;

        for (size_t i = 0; i < count; ++i) {
            uptr ent = memory::read<uptr>(b + i * 8);
            if (valid(ent, base))
                out.insert(ent);
        }
        break;
    }
}

static void restore(uptr entity) {
    bool live = valid(entity, memory::base());
    auto layersIt = byEnt.find(entity);
    if (layersIt != byEnt.end()) {
        if (live) {
            for (uptr layer : layersIt->second) {
                if (!ok(layer))
                    continue;
                auto bit = layers.find(layer);
                if (bit == layers.end())
                    continue;
                const auto& b = bit->second;
                memory::write<uint8_t>(layer + Offsets::MaterialLayer::FillModeByte, b.fill);
                memory::write<uint32_t>(layer + Offsets::MaterialLayer::MatFlags, b.flags);
                memory::write<uint32_t>(layer + Offsets::MaterialLayer::Param, b.param);
                memory::write<uint32_t>(layer + Offsets::MaterialLayer::Flags2, b.flags2);
                memory::write<uint32_t>(layer + Offsets::MaterialLayer::ColorData, b.color);
                layers.erase(bit);
            }
        } else {
            for (uptr layer : layersIt->second)
                layers.erase(layer);
        }
        byEnt.erase(layersIt);
    }

    auto it = eb.find(entity);
    if (it != eb.end()) {
        if (live && ok(entity)) {
            uint32_t qid = q(it->second);
            memory::write<uint32_t>(entity + Offsets::FastClusterEntity::RenderQueueId, qid);
        }
        eb.erase(it);
    }
    seen.erase(entity);
}

static void reset() {
    {
        std::lock_guard lock(mx);
        auto saved = seen;
        for (uptr e : saved)
            restore(e);
        layers.clear();
        eb.clear();
        byEnt.clear();
        seen.clear();
    }
    setOcc(false);
}

static void scrub(uptr entity) {
    uptr base = memory::base();
    if (!valid(entity, base))
        return;

    std::lock_guard lock(mx);
    auto it = eb.find(entity);
    if (it != eb.end()) {
        uint32_t qid = q(it->second);
        if (it->second != qid)
            it->second = qid;
        memory::write<uint32_t>(entity + Offsets::FastClusterEntity::RenderQueueId, qid);
    }
    uint8_t alpha = memory::read<uint8_t>(entity + Offsets::FastClusterEntity::AlphaByte);
    if (alpha == 0)
        memory::write<uint8_t>(entity + Offsets::FastClusterEntity::AlphaByte, 255);

    uptr arr = memory::read<uptr>(entity + Offsets::FastClusterEntity::TechniqueArrayPtr);
    uptr begin = memory::read<uptr>(arr + Offsets::TechniqueArray::BeginOffset);
    uptr end = memory::read<uptr>(arr + Offsets::TechniqueArray::EndOffset);
    if (!ok(begin) || !ok(end) || end <= begin)
        return;
    size_t count = (end - begin) / Offsets::MaterialLayer::Stride;
    if (count == 0 || count > max)
        return;

    for (size_t i = 0; i < count; ++i) {
        uptr layer = begin + i * Offsets::MaterialLayer::Stride;
        if (!ok(layer))
            continue;
        auto bit = layers.find(layer);
        if (bit != layers.end()) {
            const auto& b = bit->second;
            memory::write<uint8_t>(layer + Offsets::MaterialLayer::FillModeByte, b.fill);
            memory::write<uint32_t>(layer + Offsets::MaterialLayer::MatFlags, b.flags);
            memory::write<uint32_t>(layer + Offsets::MaterialLayer::Param, b.param);
            memory::write<uint32_t>(layer + Offsets::MaterialLayer::Flags2, b.flags2);
            memory::write<uint32_t>(layer + Offsets::MaterialLayer::ColorData, b.color);
            continue;
        }
        uint8_t fill = memory::read<uint8_t>(layer + Offsets::MaterialLayer::FillModeByte);
        if (fill == 1)
            memory::write<uint8_t>(layer + Offsets::MaterialLayer::FillModeByte, 0);
    }
}

static int sty(const std::string& v) {
    return v == "Wireframe" ? 1 : 0;
}

static bool mesh(int v) {
    return v == 0;
}

static bool isWire(int v) {
    return v == 1 || v == 2;
}

static void clear(uptr entity) {
    uptr base = memory::base();
    if (!valid(entity, base))
        return;
    uptr arr = memory::read<uptr>(entity + Offsets::FastClusterEntity::TechniqueArrayPtr);
    uptr begin = memory::read<uptr>(arr + Offsets::TechniqueArray::BeginOffset);
    uptr end = memory::read<uptr>(arr + Offsets::TechniqueArray::EndOffset);
    if (!ok(begin) || !ok(end) || end <= begin)
        return;
    size_t count = (end - begin) / Offsets::MaterialLayer::Stride;
    if (count == 0 || count > max)
        return;
    for (size_t i = 0; i < count; ++i) {
        uptr layer = begin + i * Offsets::MaterialLayer::Stride;
        if (!ok(layer))
            continue;
        uint8_t fill = memory::read<uint8_t>(layer + Offsets::MaterialLayer::FillModeByte);
        if (fill == 1)
            memory::write<uint8_t>(layer + Offsets::MaterialLayer::FillModeByte, 0);
    }
}

static void set(uptr entity, int styv, int color) {
    uptr base = memory::base();
    if (!valid(entity, base))
        return;
    {
        std::lock_guard lock(mx);
        if (!eb.count(entity)) {
            eb[entity] = q(memory::read<uint32_t>(entity + Offsets::FastClusterEntity::RenderQueueId));
        }
    }

    memory::write<uint32_t>(entity + Offsets::FastClusterEntity::RenderQueueId, 10);

    uptr arr = memory::read<uptr>(entity + Offsets::FastClusterEntity::TechniqueArrayPtr);
    uptr begin = memory::read<uptr>(arr + Offsets::TechniqueArray::BeginOffset);
    uptr end = memory::read<uptr>(arr + Offsets::TechniqueArray::EndOffset);
    if (!ok(begin) || !ok(end) || end <= begin)
        return;
    size_t count = (end - begin) / Offsets::MaterialLayer::Stride;
    if (count == 0 || count > max)
        return;
    uint32_t param = static_cast<uint32_t>(color + 1);

    for (size_t i = 0; i < count; ++i) {
        uptr layer = begin + i * Offsets::MaterialLayer::Stride;
        if (!ok(layer))
            continue;

        {
            std::lock_guard lock(mx);
            if (!layers.count(layer)) {
                Layer b{};
                b.fill = memory::read<uint8_t>(layer + Offsets::MaterialLayer::FillModeByte);
                b.flags = memory::read<uint32_t>(layer + Offsets::MaterialLayer::MatFlags);
                b.param = memory::read<uint32_t>(layer + Offsets::MaterialLayer::Param);
                b.flags2 = memory::read<uint32_t>(layer + Offsets::MaterialLayer::Flags2);
                b.color = memory::read<uint32_t>(layer + Offsets::MaterialLayer::ColorData);
                layers[layer] = b;
                byEnt[entity].push_back(layer);
            }
            seen.insert(entity);
        }

        uint32_t value = param;
        if (styv == 0) {
            std::lock_guard lock(mx);
            auto bit = layers.find(layer);
            if (bit != layers.end())
                value = bit->second.param;
        }

        if (styv == 0)
            ghost(layer, value);
        else
            wire(layer, value);
    }
}

static void gather(uptr character, uptr base, std::unordered_set<uptr>& entities) {
    std::vector<uptr> ps;
    walk(character, ps);
    std::unordered_set<uptr> nodes;
    for (uptr part : ps) {
        uptr node = memory::read<uptr>(part + Offsets::BasePart::ClusterNode);
        if (!ok(node) || !nodes.insert(node).second)
            continue;
        uptr cl = cluster(node, base);
        if (!ok(cl))
            continue;
        find(cl, base, entities);
    }
}

int run(bool background) {
    // offsets dumped without the renderer layout (roblox update the dumper couldn't read): chams stay off
    if (!static_cast<uptr>(Offsets::FastClusterEntity::VTableRva) || !static_cast<uptr>(Offsets::TechniqueArray::EndOffset))
        return 0;

    bool on = false;
    int last = -1;
    int color0 = -1;
    uint64_t epoch = 0;

    while (background && !api::stopping()) {
        if (epoch != api::current()->epoch) {
            reset();
            on = false;
            last = -1;
            epoch = api::current()->epoch;
        }

        if (!api::ready()) {
            if (on) {
                reset();
                on = false;
                last = -1;
                color0 = -1;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }
        if (!Offsets::FastClusterEntity::VTableRva) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        const auto& cfg = config::current().chams;
        if (!cfg.enabled) {
            if (on) {
                reset();
                on = false;
                last = -1;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        on = true;
        uptr base = memory::base();
        if (!base) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }
        setOcc(true);
        auto local = localplayer::get();
        const auto& filters = cfg;
        std::unordered_set<uptr> want;

        for (auto player : gov::players()) {
            if (checks::skip(player, local.player, config::current().whitelist.esp, filters.friendcheck))
                continue;
            if (player == local.player && !filters.allowLocalplayer)
                continue;
            if (player != local.player && !filters.allowLocalplayerTeam && checks::sameTeam(player, local.player))
                continue;
            auto character = gov::character(player);
            auto hum = gov::humanoid(character);
            if (!memory::valid(character) || !checks::alive(hum))
                continue;
            gather(character, base, want);
        }

        if (filters.humanoids) {
            for (const auto& model : humanoids::models()) {
                if (!memory::valid(model.inst) || !checks::alive(model.humanoid))
                    continue;
                gather(model.inst, base, want);
            }
        }
        const int style = sty(cfg.style);
        {
            std::lock_guard lock(mx);
            for (auto it = seen.begin(); it != seen.end();) {
                if (!want.count(*it)) {
                    uptr e = *it;
                    ++it;
                    restore(e);
                } else {
                    ++it;
                }
            }
        }
        if (mesh(style) && isWire(last)) {
            for (uptr e : want) {
                scrub(e);
                clear(e);
            }
        }
        int color = cfg.colorIndex;
        bool changed = style != last || color != color0;
        for (uptr e : want) {
            bool has = false;
            {
                std::lock_guard lock(mx);
                has = seen.count(e) != 0;
            }
            if (changed || !has)
                set(e, style, color);
        }
        last = style;
        color0 = color;

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    reset();
    return 0;
}

}
