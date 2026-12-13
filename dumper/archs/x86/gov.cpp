#include "dm.hpp"
#include <algorithm>
#include <unordered_set>
#include <cstring>

namespace x86::gov {

using ::gov::Model;
using ::gov::Game;
using ::gov::Chain;

static std::string stringAt(uptr addr) {
    auto text = memory::readString(addr);
    for (uptr off = 0; text.empty() && off < 0x40; ++off)
        text = memory::rawString(addr + off);
    return text;
}

static std::vector<instance::Layout> layouts(uptr game) {
    std::vector<instance::Layout> out;

    for (uptr descOff = 0x10; descOff < 0x200; descOff += 8) {
        auto desc = memory::read<uptr>(game + descOff);
        if (!memory::valid(desc))
            continue;
        for (uptr classOff = 0; classOff < 0x80; classOff += 8) {
            auto classStr = memory::read<uptr>(desc + classOff);
            if (!memory::valid(classStr))
                continue;
            if (stringAt(classStr) != "DataModel")
                continue;

            for (uptr nameBase = 0x20; nameBase < 0x300; nameBase += 8) {
                auto nameStr = memory::read<uptr>(game + nameBase);
                if (!memory::valid(nameStr))
                    continue;
                auto name = stringAt(nameStr);
                if (name == "Ugc")
                    out.push_back({nameBase, 0, descOff, classOff, 0});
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

    if (engines.size() != 1)
        dump::couldntFind();

    dump::engine = engines.front().object;

    std::vector<Game> games;
    std::unordered_set<uptr> seenGame;
    for (const auto& model : models) {
        auto object = model.object;
        if (!seenGame.insert(object).second)
            continue;
        if (memory::read<uptr>(object + 8) != object)
            continue;
        auto found = layouts(object);
        if (found.empty())
            continue;
        auto layout = found.front();
        bool consistent = std::all_of(found.begin(), found.end(), [&](const instance::Layout& l) {
            return l.nameBase == layout.nameBase && l.descriptor == layout.descriptor &&
                   l.className == layout.className;
        });
        if (consistent)
            games.push_back({object, layout});
    }

    std::vector<Chain> chains;
    for (const auto& model : models) {
        if (!::gov::owns(model))
            continue;

        for (const auto& g : games) {
            if (model.object == g.inst || rtti::complete(model.object) != rtti::complete(g.inst))
                continue;
            for (intptr_t off = -0x400; off <= 0x400; off += 8) {
                if (memory::read<uptr>(model.object + off) == g.inst)
                    chains.push_back({model.slot, model.object, g.inst, off, g.layout});
            }
        }
    }

    std::sort(chains.begin(), chains.end(), [](const Chain& a, const Chain& b) {
        return a.slot < b.slot;
    });
    bool unique = !chains.empty();
    for (const auto& c : chains) {
        if (c.fake != chains.front().fake || c.game != chains.front().game || c.offset != chains.front().offset)
            unique = false;
    }

    if (!unique)
        dump::couldntFind();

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
