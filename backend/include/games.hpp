#pragma once

#include "roblox.hpp"

namespace games::flingthingsandpeople {

using uptr = uintptr_t;

bool active();
bool silent();

namespace features::aimbot {

bool pick(uintptr_t& target, visual::Vec3& point);

}

}
