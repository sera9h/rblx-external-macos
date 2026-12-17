#include "dm.hpp"
#include <iostream>
#include <charconv>
#include <exception>
#include <filesystem>

static void finish() {
    std::cout << "done\n";
    std::cout << "dumper by: @yeenrux <3\n";
    std::cout << "inspired by: https://git.imtheo.lol/theo/RbxDumperV2\n"; // much love to theo <333
}

static int number(const char* text) {
    std::string value(text);
    int out = 0;
    auto result = std::from_chars(value.data(), value.data() + value.size(), out);
    if (result.ec != std::errc{} || result.ptr != value.data() + value.size() || out <= 0)
        dump::couldntFind();
    return out;
}

int main(int argc, char** argv) {
    try {
        pid_t pid = 0;
        std::string output;

        for (int i = 1; i < argc; ++i) {
            auto arg = std::string(argv[i]);
            if (arg == "--pid" && i + 1 < argc) {
                pid = number(argv[++i]);
                continue;
            }

            if (arg == "--output" && i + 1 < argc) {
                output = argv[++i];
                continue;
            }

            if (arg == "--viewport" && i + 2 < argc) {
                dump::width = number(argv[++i]);
                dump::height = number(argv[++i]);
                continue;
            }

            dump::couldntFind();
        }

        dump::started = std::chrono::steady_clock::now();
        std::cout << std::unitbuf;

        if (!memory::attach(pid))
            dump::couldntFind();

        if (output.empty()) {
            output = std::string(BUILD) + (arch::isX86() ? "/offsets-x86.hpp" : "/offsets-arm.hpp");
        }
        arch::log();
        gov::scan();
        instance::scan();
        fastflags::scan();
        instance::findFirstChild(services::WorkspaceService(), "GetAJob");
        lighting::scan();
        taskscheduler::scan();
        datamodel::scan();
        workspace::scan();
        renderview::scan();
        propertymap::scan();
        guiservice::scan();
        arch::raycast();
        arch::tasks();
        visualengine::scan();
        camera::scan();
        intvalue::scan();
        objectvalue::scan();
        script::scan();

        auto hum = player::scan();
        friendservice::scan();
        userinputservice::scan();
        humanoid::scan(hum);
        basepart::scan();
        // the renderer layout (chams only) is read from roblox's machine code and can break on an update:
        // keep going without it, leave its offsets at 0 so the backend turns chams off
        try {
            renderer::scan();
        } catch (const std::exception&) {
            std::cerr << "renderer layout not found: chams offsets left at 0, chams disabled\n";
            for (const char* field : {
                     "FastCluster::VTableRva", "FastCluster::VTableRvaSub", "FastCluster::MeshEntityVTableRva",
                     "FastClusterBinding::VTableRva", "FastClusterBinding::Owner", "FastClusterEntity::VTableRva",
                     "FastClusterEntity::RenderEntityVTableRva", "FastClusterEntity::TechniqueArrayPtr",
                     "FastClusterEntity::RenderQueueId", "FastClusterEntity::AlphaByte", "TechniqueArray::BeginOffset",
                     "TechniqueArray::EndOffset", "MaterialLayer::Stride", "MaterialLayer::FillModeByte",
                     "MaterialLayer::MatFlags", "MaterialLayer::Param", "MaterialLayer::Flags2", "MaterialLayer::ColorData",
                     "FastCluster::OcclusionFlag", "BasePart::ClusterNode"})
                dump::add(field, 0);
        }
        // remote spy hooks are also read from roblox's machine code: keep going without them
        // (missing offsets are filled with 0 when the header is merged, the backend then refuses to start the remote spy)
        try {
            remote::scan();
        } catch (const std::exception&) {
            std::cerr << "remote spy functions not found: remote spy disabled\n";
        }
        dump::save(output);
        dump::print();
        finish();
        memory::close();
        return 0;
    } catch (const std::exception& error) {
        memory::close();
        std::cerr << error.what() << '\n';
        return 1;
    }
}
