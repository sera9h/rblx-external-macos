#include "dm.hpp"

namespace remote {

void scan() {
    if (arch::isX86())
        dump::add(x86::remote());
    else
        dump::add(arm64::remote());
}

}
