#include "dm.hpp"

namespace dump {

uptr property(const std::string& name, const std::string& owner) {
    return one(arch::fields(name, owner));
}

uptr number(uptr object, float value, size_t limit) { // float
    return one(matches(object, &value, sizeof(value), limit));
}

uptr number(uptr object, int value, size_t limit) { // int
    return one(matches(object, &value, sizeof(value), limit));
}

uptr pointer(uptr object, uptr value, size_t limit) {
    return one(matches(object, &value, sizeof(value), limit, 8));
}

uptr vector(uptr object, Vec3 value, size_t limit) {
    return one(matches(object, &value, sizeof(value), limit));
}

uptr string(uptr object, const std::string& value, size_t limit) {
    std::vector<uptr> found;

    for (uptr off = 0; off < limit; off += 8) {
        if (memory::readString(object + off) == value)
            found.push_back(off);
    }

    return one(found);
}

}
