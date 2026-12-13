#include "dm.hpp"

namespace guiservice {

void scan() {
    auto service = instance::walk("game.GuiService");
    auto offset = dump::one(arch::fields("MenuIsOpen", "GuiService", service));
    uint8_t value = 0;
    if (!memory::read(service + offset, &value, sizeof(value)) || value > 1)
        dump::couldntFind();

    dump::add("GuiService::MenuIsOpen", offset);
}

}
