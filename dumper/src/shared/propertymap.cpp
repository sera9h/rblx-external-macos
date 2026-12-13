#include "dm.hpp"
#include <set>

namespace propertymap {

bool plsValid(uptr object, const Layout& layout) {
    auto descriptor = memory::read<uptr>(object + instance::layout.descriptor);
    if (!memory::inImage(descriptor))
        return false;

    auto map = descriptor + layout.propertyMap;
    uptr entries = 0;
    uint32_t mask = 0;

    if (!memory::read(map + layout.entries, &entries, sizeof(entries)) || !memory::valid(entries) || !memory::read(map + layout.mask, &mask, sizeof(mask)) || !mask || mask > 0xffff || (mask & (mask + 1)))
        return false;

    std::set<std::string> names;

    for (uint32_t i = 0; i <= mask; ++i) {
        auto entry = entries + i * layout.entrySize;
        uint32_t state = 0;

        if (!memory::read(entry + layout.entryState, &state, sizeof(state)))
            return false;

        if (state)
            continue;

        uptr prop = 0;
        if (!memory::read(entry, &prop, sizeof(prop)))
            return false;

        if (!prop)
            continue;

        if (!memory::inImage(prop))
            continue;

        auto name = memory::readString(memory::read<uptr>(prop + layout.name));
        if (name.empty())
            return false;

        if (name == "Name" || name == "Parent") {
            uint16_t flags = 0;
            if (!memory::read(prop + layout.scriptable, &flags, sizeof(flags)) || !(flags & layout.scriptableBit))
                return false;

            names.insert(name);
        }
    }

    return names.size() == 2;
}

void add(const Layout& layout) {
    dump::add("Instance::PropertyMap", layout.propertyMap);
    dump::add("Property::Name", layout.name);
    dump::add("Property::Scriptable", layout.scriptable);
    dump::add("Property::ScriptableBit", layout.scriptableBit);
    dump::add("PropertyMap::Entries", layout.entries);
    dump::add("PropertyMap::EntrySize", layout.entrySize);
    dump::add("PropertyMap::EntryState", layout.entryState);
    dump::add("PropertyMap::Mask", layout.mask);
}

}
