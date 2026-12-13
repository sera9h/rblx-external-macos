#include "dm.hpp"

namespace gov {

bool owns(const Model& model) {
    auto slot = memory::base() + model.slot;
    auto control = memory::read<uptr>(slot + sizeof(uptr));
    auto object = rtti::complete(model.object);
    if (!object || !memory::valid(control))
        return false;

    std::array<uptr, 0x400> refs{};
    if (!memory::read(dump::engine, refs.data(), sizeof(refs)))
        return false;

    for (size_t i = 0; i + 1 < refs.size(); ++i) {
        if (refs[i + 1] == control && rtti::complete(refs[i]) == object)
            return true;
    }

    return false;
}

}
