





////////////////////////////////////////////////////////
////////////////////////////
//////////////
// PLEASE USE 'config.jsonc' TO EDIT THE CONFIG OPTIONS             <---------------------------------
//////////////
////////////////////////////
////////////////////////////////////////////////////////
// -yeenrux






#include "dm.hpp"
#include <cstdlib>
#include <fstream>

namespace config {

Data settings;

Data load(const std::string& path) {
    std::string source = path;
    if (const char* home = std::getenv("HOME")) {
        auto saved = std::string(home) + "/Documents/Seraph/External/Configs/config.jsonc";
        std::ifstream check(saved);
        if (check)
            source = std::move(saved);
    }

    std::ifstream file(source);
    std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    settings = parse(text);
    return settings;
}

}
