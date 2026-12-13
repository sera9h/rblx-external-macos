#include "dm.hpp"
#include <cstring>
#include <map>
#include <algorithm>

namespace arm64::gov {

using ::gov::Model;
using ::gov::Game;
using ::gov::Chain;

static std::vector<instance::Layout> layouts(uptr game) {
    std::vector<instance::Layout> out;
    for (uptr descOff = 0x10; descOff < 0x100; descOff += 8) {
        auto desc = memory::read<uptr>(game + descOff);
        if (!memory::valid(desc))
            continue;
        for (uptr classOff = 0; classOff < 0x40; classOff += 8) {
            if (memory::rawString(memory::read<uptr>(desc + classOff)) != "DataModel")
                continue;
            for (uptr nameBase = 0x20; nameBase < 0x140; nameBase += 8) {
                auto ptr = memory::read<uptr>(game + nameBase);
                if (!memory::valid(ptr))
                    continue;
                for (uptr nameOff = 0; nameOff < 0x30; nameOff += 8) {
                    auto name = memory::rawString(ptr + nameOff);
                    if (name == "Ugc")
                        out.push_back({nameBase, nameOff, descOff, classOff, 0});
                }
            }
        }
    }
    return out;
}

void scan() {
    memory::cache(true);
    std::vector<Model> models;
    std::vector<Model> engines;
    for (const auto& seg : memory::segments) {
        if (seg.name.rfind("__DATA", 0) != 0)
            continue;
        for (size_t at = 0; at < seg.size; at += 0x10000) {
            std::vector<uint8_t> bytes(std::min<size_t>(0x10000, seg.size - at));
            if (!memory::read(seg.start + at, bytes.data(), bytes.size()))
                continue;
            for (size_t i = 0; i + 8 <= bytes.size(); i += 8) {
                uptr object;
                std::memcpy(&object, bytes.data() + i, 8);
                if (!memory::valid(object))
                    continue;
                auto type = rtti::name(object);
                auto slot = seg.start + at + i - memory::base();
                if (type == "RBX::DataModel")
                    models.push_back({slot, object});
                else if (type == "RBX::Graphics::VisualEngine")
                    engines.push_back({slot, object});
            }
        }
    }

    if (engines.empty())
        dump::couldntFind();

    dump::engine = engines.front().object;

    std::vector<Chain> chains;
    std::map<uptr, std::vector<std::pair<uptr, instance::Layout>>> objects;
    for (const auto& model : models) {
        if (!::gov::owns(model))
            continue;

        auto top = rtti::complete(model.object);

        if (!top)
            continue;
        if (!objects.count(top)) {
            auto& found = objects[top];
            for (uptr sub = 0; sub < 0x600; sub += 8) {
                uptr inst = top + sub;

                if (memory::read<uptr>(inst + 8) != inst)
                    continue;
                for (auto layout : layouts(inst))
                    found.emplace_back(inst, layout);
            }
        }

        for (auto [inst, layout] : objects[top]) {
            for (intptr_t off = -0x400; off <= 0x400; off += 8) {
                if (memory::read<uptr>(model.object + off) == inst)
                    chains.push_back({model.slot, model.object, inst, off, layout});
            }
        }
    }

    std::sort(chains.begin(), chains.end(), [](const Chain& a, const Chain& b) {
        return a.slot < b.slot;
    });
    if (chains.empty())
        dump::couldntFind();

    for (const auto& chain : chains) {
        if (chain.fake != chains.front().fake || chain.game != chains.front().game || chain.offset != chains.front().offset)
            dump::couldntFind();
    }

    auto chain = chains.front();
    dump::game = chain.game;
    dump::fake = chain.fake;
    instance::layout = chain.layout;
    memory::cache(false);

    dump::add("FakeDataModel::Pointer", chain.slot);
    dump::add("FakeDataModel::RealDataModel", chain.offset);
    dump::add("VisualEngine::Pointer", engines.front().slot);
}

}
