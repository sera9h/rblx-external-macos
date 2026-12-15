#include "dm.hpp"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <cstring>
#include <map>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <algorithm>
#include <cctype>

namespace dump {

static std::map<std::string, intptr_t> fields;
static std::map<std::string, std::array<unsigned char, 16>> sigs;
uptr game = 0;
uptr engine = 0;
uptr fake = 0;
uptr view = 0;
int width = 0;
int height = 0;
std::chrono::steady_clock::time_point started;

static std::map<std::string, std::string> names(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file)
        couldntFind();

    std::map<std::string, std::string> out;
    std::string line, group;
    bool offsets = false;

    while (std::getline(file, line)) {
        std::istringstream in(line);
        std::string word, name, type;
        in >> word;
        if (word == "namespace") {
            in >> name;
            auto indent = line.find_first_not_of(' ');
            if (indent == 0) {
                offsets = name == "Offsets";
                group.clear();
            } else if (offsets) {
                group = name;
            }
        } else if (word == "inline" && offsets) {
            in >> word >> type >> name;
            if (word != "constexpr" || group.empty() || (type != "uintptr_t" && type != "intptr_t"))
                couldntFind();
            if (!out.emplace(group + "::" + name, type).second)
                couldntFind();
        }
    }

    if (!file.eof() || out.empty())
        couldntFind();
    return out;
}

static std::map<std::string, std::string> x86Names(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file)
        couldntFind();

    std::map<std::string, std::string> out;
    std::string line, group;
    int depth = 0;
    bool inside = false;

    while (std::getline(file, line)) {
        std::istringstream in(line);
        std::string word, name, type;
        in >> word;

        if (!inside && word == "namespace") {
            in >> name;
            if (name == "X86Offsets")
                inside = true;
        } else if (inside && depth == 1 && word == "namespace") {
            in >> group;
        } else if (inside && depth == 2 && word == "inline") {
            in >> word >> type >> name;
            if (word != "constexpr" || (type != "uintptr_t" && type != "intptr_t"))
                couldntFind();
            if (!out.emplace(group + "::" + name, type).second)
                couldntFind();
        }

        if (inside)
            for (char c : line) {
                if (c == '{')
                    ++depth;
                else if (c == '}')
                    --depth;
            }

        if (depth < 0)
            couldntFind();
        if (depth == 1)
            group.clear();
        if (!depth && !out.empty())
            break;
    }

    if (out.empty())
        couldntFind();
    return out;
}

static std::string entries(const std::filesystem::path& current, const std::filesystem::path& other, const std::filesystem::path& header) {
    auto offsets = names(current);
    auto paired = names(other);
    auto x86 = x86Names(header);
    auto& x86Offsets = arch::isX86() ? offsets : paired;
    for (const auto& [field, type] : x86)
        x86Offsets[field] = type;

    std::ifstream file(header);
    if (!file)
        couldntFind();
    std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    auto start = text.find("\nOFFSET(");
    auto end = text.find("\n#undef OFFSET", start);
    if (start == std::string::npos || end == std::string::npos)
        couldntFind();

    std::string list = "\n";
    size_t count = 0;
    for (const auto& [field, type] : offsets) {
        auto found = paired.find(field);
        if (found == paired.end())
            continue;
        if (found->second != type)
            couldntFind();
        auto split = field.find("::");
        list += "OFFSET(" + field.substr(0, split) + ", " + field.substr(split + 2) + ", " + type + ")\n";
        ++count;
    }
    if (!count)
        couldntFind();

    text.replace(start, end - start, list);
    return text;
}

static void replace(std::string& text, const std::string& from, const std::string& to) {
    auto at = text.find(from);
    if (at == std::string::npos)
        couldntFind();

    text.replace(at, from.size(), to);
}

// dumper/intro.txt
static std::string intro() {
    std::ifstream file(INTRO);
    if (!file)
        couldntFind();

    std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    auto architecture = std::string(arch::name());
    std::transform(architecture.begin(), architecture.end(), architecture.begin(), ::toupper);

    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    tm local{};
    localtime_r(&time, &local);

    char zone[16]{};
    std::strftime(zone, sizeof(zone), "%Z", &local);

    std::ostringstream dumpedAt;
    dumpedAt << std::setfill('0') << std::setw(2) << local.tm_hour << ':' << std::setw(2) << local.tm_min;
    dumpedAt << ' ' << local.tm_mon + 1 << '/' << local.tm_mday << '/' << local.tm_year % 100 << " (" << zone << ')';

    auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    std::ostringstream elapsed;
    elapsed << std::fixed << std::setprecision(2) << seconds << 's';

    replace(text, "version-x", version());
    replace(text, "ARM64/X86", architecture);
    replace(text, "Total Dumped Offsets: 0", "Total Dumped Offsets: " + std::to_string(fields.size()));
    replace(text, "00:00 m/d/y (CDT)", dumpedAt.str());
    replace(text, "0.00s", elapsed.str());
    return text + "\n// roblox-app-version: " + appVersion() + "\n";
}

void add(const std::string& field, intptr_t value) {
    fields[field] = value;
}

void add(const Remote& remote) {
    fields.insert(remote.fields.begin(), remote.fields.end());
    sigs.insert(remote.sigs.begin(), remote.sigs.end());
}

intptr_t get(const std::string& field) {
    auto found = fields.find(field);
    if (found == fields.end())
        couldntFind();
    return found->second;
}

void print() {
    for (const auto& [field, value] : fields)
        std::cout << field << " = " << (value < 0 ? "-0x" : "0x") << std::hex << (value < 0 ? -value : value) << std::dec << '\n';
}

uptr one(const std::vector<uptr>& values) {
    if (values.size() != 1)
        couldntFind();
    return values.front();
}

std::vector<uptr> matches(uptr object, const void* value, size_t size, size_t limit, size_t step) {
    std::vector<uptr> out;

    for (size_t off = 0; off + size <= limit; off += step) {
        std::vector<uint8_t> data(size);
        if (memory::read(object + off, data.data(), size) && !std::memcmp(data.data(), value, size))
            out.push_back(off);
    }

    return out;
}

void save(const std::string& path) {
    memory::cache(false);
    if (instance::name(game) != "Ugc" || instance::className(game) != "DataModel")
        couldntFind();

    if (memory::read<uptr>(memory::base() + fields.at("FakeDataModel::Pointer")) != fake || memory::read<uptr>(fake + fields.at("FakeDataModel::RealDataModel")) != game)
        couldntFind();
    if (memory::read<uptr>(memory::base() + fields.at("VisualEngine::Pointer")) != engine)
        couldntFind();

    auto temp = path + ".tmp";
    std::ofstream out(temp, std::ios::trunc);
    if (!out)
        couldntFind();

    out << intro();
    out << "\n#pragma once\n\n#include <array>\n#include <cstdint>\n\nnamespace Offsets {\n";
    std::string current;

    for (const auto& [field, value] : fields) {
        auto split = field.find("::");
        auto group = field.substr(0, split);
        if (group != current) {
            if (!current.empty())
                out << "    }\n";
            out << "\n    namespace " << group << " {\n";
            current = group;
        }

        auto type = field == "FakeDataModel::RealDataModel" ? "intptr_t " : "uintptr_t ";
        auto name = field.substr(split + 2);
        auto sign = value < 0 ? "-0x" : "0x";
        auto number = value < 0 ? -value : value;

        out << "        inline constexpr " << type << name;
        out << " = " << sign << std::hex << number << ";\n";
    }

    out << "    }\n\n}\n";
    out.close();

    if (!out) {
        std::filesystem::remove(temp);
        couldntFind();
    }

    auto folder = std::filesystem::path(OFFSETS);
    auto target = folder / (arch::isX86() ? "offsets-x86.hpp" : "offsets-arm.hpp");
    bool shared = std::filesystem::absolute(path).lexically_normal() == std::filesystem::absolute(target).lexically_normal();
    auto header = folder.parent_path().parent_path() / "include/offsets.hpp";
    auto next = header.string() + ".tmp";

    if (shared) {
        auto other = folder / (arch::isX86() ? "offsets-arm.hpp" : "offsets-x86.hpp");
        auto text = entries(temp, other, header);
        std::ofstream file(next, std::ios::trunc);
        file << text;
        file.close();
        if (!file) {
            std::filesystem::remove(next);
            couldntFind();
        }
    }

    std::filesystem::rename(temp, path);
    if (shared)
        std::filesystem::rename(next, header);

    if (!sigs.empty()) {
        auto sigPath = std::filesystem::path(path).parent_path() / (arch::isX86() ? "sigs-x86.hpp" : "sigs-arm.hpp");
        auto sigTemp = sigPath.string() + ".tmp";
        std::ofstream sigFile(sigTemp, std::ios::trunc);
        if (!sigFile)
            couldntFind();

        sigFile << "#pragma once\n\n#include <array>\n#include <cstdint>\n\nnamespace Sigs {\n";
        for (const auto& [name, data] : sigs) {
            sigFile << "    inline constexpr std::array<uint8_t, 16> " << name << " = {\n        ";
            for (size_t i = 0; i < data.size(); ++i) {
                sigFile << "0x" << std::hex << std::setw(2) << std::setfill('0') << unsigned(data[i]) << ",";
                sigFile << (i + 1 == data.size() ? "\n" : " ");
            }
            sigFile << "    };\n";
        }
        sigFile << "}\n";
        sigFile.close();
        if (!sigFile) {
            std::filesystem::remove(sigTemp);
            couldntFind();
        }
        std::filesystem::rename(sigTemp, sigPath);
    }
}

}
