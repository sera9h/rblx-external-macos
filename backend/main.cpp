#include "dm.hpp"

int main() {
    api::Core api(config::load(CONFIG_PATH));

    //rbxPrint(output, "test");
    //rbxPrint(info, "test");
    //rbxPrint(warn, "test");
    //rbxPrint(error, "test");

    return api.run();
}
