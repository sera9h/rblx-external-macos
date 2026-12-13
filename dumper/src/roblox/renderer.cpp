#include "dm.hpp"
#include <array>
#include <algorithm>
#include <map>
#include <cstring>
#include <set>

namespace renderer {

using uptr = uintptr_t;

static bool text(uptr addr) {

    for (const auto& seg : memory::segments)
        if (seg.name == "__TEXT" && addr >= seg.start && addr - seg.start < seg.size)
            return true;
    return false;
}

static uptr flag(const char* name) {
    auto names = ::text::strings(name);
    std::set<uptr> found;

    for (const auto& seg : memory::segments) {
        if (seg.name != "__DATA_CONST" && seg.name != "__DATA")
            continue;

        for (size_t off = 0; off < seg.size; off += 0x10000) {
            auto size = std::min<size_t>(0x10000 + 16, seg.size - off);

            std::vector<uint8_t> bytes(size);
            if (!memory::read(seg.start + off, bytes.data(), size))
                continue;

            for (size_t i = 0; i + 24 <= size && i < 0x10000; i += 8) {

                uptr str = 0, ptr = 0;
                std::memcpy(&str, bytes.data() + i, 8);
                if (std::find(names.begin(), names.end(), str) == names.end())
                    continue;

                std::memcpy(&ptr, bytes.data() + i + 16, 8);

                auto segment = std::find_if(memory::segments.begin(), memory::segments.end(), [&](const auto& s) { return s.name == "__DATA" && ptr >= s.start && ptr - s.start < s.size; });
                if (segment != memory::segments.end() && memory::read<uptr>(ptr + 8) == str)
                    found.insert(ptr);
            }
        }
    }

    if (found.size() != 1)
        dump::couldntFind();
    return *found.begin() - memory::base();
}

template <typename F>
static void data(F fn) {

    for (const auto& seg : memory::segments) {
        if (seg.name != "__DATA_CONST" && seg.name != "__DATA")
            continue;

        for (size_t off = 0; off < seg.size; off += 0x10000) {
            auto size = std::min<size_t>(0x10000 + 32, seg.size - off);

            std::vector<uint8_t> bytes(size);
            if (!memory::read(seg.start + off, bytes.data(), size))
                continue;

            for (size_t i = 0; i < 0x10000 && i + 40 <= size; i += 8) {
                std::array<uptr, 5> words{};
                std::memcpy(words.data(), bytes.data() + i, sizeof(words));
                fn(seg.start + off + i, words);
            }
        }
    }
}

void scan() {
    const std::array<std::string, 5> names = {"N3RBX8Graphics11FastClusterE", "N3RBX8Graphics18FastClusterBindingE", "N3RBX8Graphics17FastClusterEntityE", "N3RBX8Graphics16InstancedEntity2E", "N3RBX8Graphics12RenderEntityE"};
    std::array<std::set<uptr>, 5> strings, infos, tables;
    std::set<uptr> sub;


    for (size_t i = 0; i < names.size(); ++i) {
        auto found = text::strings(names[i]);
        strings[i].insert(found.begin(), found.end());
    }


    data([&](uptr at, const auto& words) {
        for (size_t i = 0; i < names.size(); ++i)
            if (memory::valid(words[0]) && strings[i].count(words[1]))
                infos[i].insert(at);
    });


    data([&](uptr at, const auto& words) {
        for (size_t i = 0; i < names.size(); ++i) {
            if (!infos[i].count(words[1]) || !text(words[2]) || !text(words[3]) || !text(words[4]))
                continue;
            if (words[0] == 0)
                tables[i].insert(at + 16);
            else if (i == 0 && static_cast<intptr_t>(words[0]) < 0 && static_cast<intptr_t>(words[0]) >= -0x1000)
                sub.insert(at + 16);
        }
    });


    auto one = [](const std::set<uptr>& values) { return dump::one({values.begin(), values.end()}) - memory::base(); };
    auto cluster = one(tables[0]);
    auto subCluster = one(sub);
    auto binding = one(tables[1]);
    auto entity = one(tables[2]);
    auto mesh = one(tables[3]);
    auto render = one(tables[4]);


    renderer::Layout layout{};
    uptr alpha = 0;
    if (arch::isX86()) {
        auto change = memory::read<uptr>(memory::base() + binding + 0x38);
        std::array<uint8_t, 11> owner{};
        if (!memory::read(change, owner.data(), owner.size()) || owner[0] != 0x48 || owner[1] != 0x8b || owner[2] != 0x4f || owner[4] != 0x80 || owner[5] != 0xb9)
            dump::couldntFind();
        layout.owner = owner[3];

        auto submit = memory::read<uptr>(memory::base() + entity + 0x30);
        std::array<uint8_t, 0x200> code{};
        if (!memory::read(submit, code.data(), code.size()))
            dump::couldntFind();
        std::set<uptr> queues, techniques, helpers;
        for (size_t i = 0; i + 8 < code.size(); ++i) {
            if (code[i] == 0x41 && code[i + 1] == 0x8b && code[i + 2] == 0x4e && code[i + 4] == 0x41 && code[i + 5] == 0x0f && code[i + 6] == 0xa3 && code[i + 7] == 0xcf)
                queues.insert(code[i + 3]);
            if (i + 16 <= code.size() && code[i] == 0x49 && code[i + 1] == 0x8b && code[i + 2] == 0x7e && code[i + 4] == 0x44 && code[i + 5] == 0x89 && code[i + 6] == 0xe6 && code[i + 7] == 0x44 && code[i + 8] == 0x89 && code[i + 10] == 0xe8) {
                techniques.insert(code[i + 3]);
                int32_t disp = 0;
                std::memcpy(&disp, code.data() + i + 11, 4);
                helpers.insert(submit + i + 15 + disp);
            }
        }
        layout.queue = dump::one({queues.begin(), queues.end()});
        layout.technique = dump::one({techniques.begin(), techniques.end()});

        std::set<uptr> alphas;
        for (auto ref : x86::textReferences(memory::base() + render)) {
            std::array<uint8_t, 24> ctor{};
            if (!memory::read(ref, ctor.data(), ctor.size()))
                continue;

            for (size_t i = 0; i + 8 <= ctor.size(); ++i)
                if (ctor[i] == 0x44 && ctor[i + 1] == 0x89 && ctor[i + 2] == 0x4f && ctor[i + 3] == layout.queue && ctor[i + 4] == 0x44 && ctor[i + 5] == 0x88 && ctor[i + 6] == 0x57)
                    alphas.insert(ctor[i + 7]);
        }
        alpha = dump::one({alphas.begin(), alphas.end()});

        auto helper = dump::one({helpers.begin(), helpers.end()});
        std::array<uint8_t, 0x40> bytes{};
        if (!memory::read(helper, bytes.data(), bytes.size()) || bytes[0] != 0x48 || bytes[1] != 0x8b || bytes[2] != 0x07 || bytes[3] != 0x48 || bytes[4] != 0x8b || bytes[5] != 0x7f)
            dump::couldntFind();
        layout.begin = 0;
        layout.end = bytes[6];

        std::set<uptr> strides;
        for (size_t i = 0; i + 6 <= bytes.size(); ++i) {
            if (bytes[i] == 0x48 && bytes[i + 1] == 0x05) {
                uint32_t value = 0;
                std::memcpy(&value, bytes.data() + i + 2, 4);
                strides.insert(value);
            }
        }
        layout.stride = dump::one({strides.begin(), strides.end()});

        auto bind = memory::read<uptr>(memory::base() + entity + 0x18);
        std::array<uint8_t, 0x300> binder{};
        if (!memory::read(bind, binder.data(), binder.size()))
            dump::couldntFind();

        std::set<std::array<uptr, 2>> states;
        for (size_t i = 0; i + 8 <= binder.size(); ++i) {
            if (binder[i] == 0x48 && binder[i + 1] == 0x8d && binder[i + 2] == 0x72 && binder[i + 4] == 0x48 && binder[i + 5] == 0x83 && binder[i + 6] == 0xc2)
                states.insert({binder[i + 3], binder[i + 7]});
        }
        if (states.size() != 1 || (*states.begin())[1] != (*states.begin())[0] + 12)
            dump::couldntFind();
        layout.raster = (*states.begin())[0];
        layout.blend = (*states.begin())[1];
    } else {
        layout = arm64::rendererLayout(memory::base() + entity, memory::base() + binding);
        std::array<uptr, 2> materials{};
        alpha = arm64::rendererAlpha(memory::base() + render, layout.queue, materials);
    }


    uptr node = 0;
    if (dump::game) {
        auto workspace = services::WorkspaceService();
        std::map<uptr, size_t> counts;
        std::vector<uptr> parts;
        for (auto model : instance::children(workspace)) {
            if (instance::className(model) != "Model")
                continue;
            for (auto part : instance::children(model)) {
                auto cls = instance::className(part);
                if (cls != "Part" && cls != "MeshPart")
                    continue;
                parts.push_back(part);
                for (uptr off = 0x80; off < 0x400; off += 8) {
                    auto ptr = memory::read<uptr>(part + off);
                    auto vt = memory::read<uptr>(ptr);
                    if (vt == memory::base() + cluster || vt == memory::base() + subCluster || vt == memory::base() + binding)
                        ++counts[off];
                }
            }
        }

        size_t best = 0;
        bool tied = false;
        for (auto [off, count] : counts) {
            if (count > best) {
                node = off;
                best = count;
                tied = false;
            } else if (count == best) {
                tied = true;
            }
        }
        if (best < 3 || tied)
            dump::couldntFind();


        std::set<uptr> clusters, entities;
        for (auto part : parts) {
            auto ptr = memory::read<uptr>(part + node);
            auto root = rtti::complete(ptr);
            if (memory::read<uptr>(root) == memory::base() + cluster)
                clusters.insert(root);
        }
        for (auto root : clusters) {
            for (uptr off = 0; off < 0x400; off += 8) {
                auto begin = memory::read<uptr>(root + off);
                auto end = memory::read<uptr>(root + off + 8);
                if (!memory::valid(begin) || end <= begin || end - begin > 0x8000 || (end - begin) % 8)
                    continue;
                for (uptr at = begin; at < end; at += 8) {
                    auto ptr = memory::read<uptr>(at);
                    auto vt = memory::read<uptr>(ptr);
                    if (vt == memory::base() + entity || vt == memory::base() + mesh || vt == memory::base() + render)
                        entities.insert(ptr);
                }
            }
        }

        size_t valid = 0;
        for (auto e : entities) {
            auto ptr = memory::read<uptr>(e + layout.technique);
            auto begin = memory::read<uptr>(ptr + layout.begin);
            auto end = memory::read<uptr>(ptr + layout.end);
            if (layout.stride && memory::valid(begin) && end > begin && end - begin <= 0x10000 && (end - begin) % layout.stride == 0 && memory::read<uint32_t>(e + layout.queue) <= 16)
                ++valid;
        }
        if (valid < 3)
            dump::couldntFind();
    }


    dump::add("FastCluster::VTableRva", cluster);
    dump::add("FastCluster::VTableRvaSub", subCluster);
    dump::add("FastCluster::MeshEntityVTableRva", mesh);
    dump::add("FastClusterBinding::VTableRva", binding);
    dump::add("FastClusterBinding::Owner", layout.owner);
    dump::add("FastClusterEntity::VTableRva", entity);
    dump::add("FastClusterEntity::RenderEntityVTableRva", render);
    dump::add("FastClusterEntity::TechniqueArrayPtr", layout.technique);
    dump::add("FastClusterEntity::RenderQueueId", layout.queue);
    dump::add("FastClusterEntity::AlphaByte", alpha);
    dump::add("TechniqueArray::BeginOffset", layout.begin);
    dump::add("TechniqueArray::EndOffset", layout.end);
    dump::add("MaterialLayer::Stride", layout.stride);
    dump::add("MaterialLayer::FillModeByte", layout.raster + 1);
    dump::add("MaterialLayer::MatFlags", layout.raster + 8);
    dump::add("MaterialLayer::Param", layout.blend);
    dump::add("MaterialLayer::Flags2", layout.blend + 4);
    dump::add("MaterialLayer::ColorData", layout.blend + 8);
    dump::add("FastCluster::OcclusionFlag", flag("DebugDisableFastClusterOcclusionCulling"));
    if (node)
        dump::add("BasePart::ClusterNode", node);
}

}
