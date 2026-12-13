#include "dm.hpp"

namespace humanoid {

int run(bool) {
    auto inst = localplayer::get().humanoid;
    walkspeed::run(inst);
    jumppower::run(inst);
    jumpheight::run(inst);
    usejumppower::run(inst);
    return 0;
}

}
