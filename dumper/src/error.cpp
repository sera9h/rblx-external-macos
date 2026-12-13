#include "dm.hpp"
#include <stdexcept>

// i wanna do more errors later but i'm tired as fuck 

namespace dump {

[[noreturn]] void couldntFind() {
    throw std::runtime_error("couldn't find");
}

[[noreturn]] void x86Unsupported() {
    throw std::runtime_error("unsupported on x86");
}

}