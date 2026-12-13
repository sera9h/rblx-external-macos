#include "dm.hpp"
#include <Luau/Compiler.h>
#include <Luau/BytecodeBuilder.h>
#include <Luau/BytecodeUtils.h>
#include "signer/include/signer.h"
#define XXH_INLINE_ALL
#include "xxhash.h"
#include <iostream>
#include <zstd.h>
#include <cstring>
#include <fstream>
#include <iterator>

namespace script {

class Encoder : public Luau::BytecodeEncoder {
    void encode(uint32_t* data, size_t count) override {
        for (size_t i = 0; i < count;) {
            auto& opcode = *reinterpret_cast<uint8_t*>(data + i);
            if (LuauOpcode(opcode) == LOP_CAPTURE && ((data[i] >> 8) & 0xFF) == LCT_REF) // this was set to 0x0 which was triggering a detection
                data[i] |= 0xFF000000;

            i += Luau::getOpLength(LuauOpcode(opcode));
            opcode *= 227;
        }
    }
};

static std::string compile(const std::string& text) {
    static Encoder encoder;
    Luau::CompileOptions options;
    options.debugLevel = 1;
    options.optimizationLevel = 1;
    options.vectorLib = "Vector3";
    options.vectorCtor = "new";
    options.vectorType = "Vector3";

    return Luau::compile(text, options, {}, &encoder);
}

std::string syntax(const std::string& text) {
    auto bc = compile(text);
    if (bc.empty())
        return "compile failed";

    return bc[0] == '\0' ? std::string(bc.c_str() + 1) : std::string{};
}

static std::vector<uint8_t> compress(const std::vector<uint8_t>& bc) {
    auto max = ZSTD_compressBound(bc.size());
    std::vector<uint8_t> out(max + 8);
    uint32_t size = bc.size();

    memcpy(out.data(), "RSB1", 4);
    memcpy(out.data() + 4, &size, sizeof(size));

    auto n = ZSTD_compress(out.data() + 8, max, bc.data(), bc.size(), ZSTD_maxCLevel());
    if (ZSTD_isError(n))
        return {};

    out.resize(n + 8);

    uint32_t key = XXH32(out.data(), out.size(), 42);
    auto k = reinterpret_cast<uint8_t*>(&key);

    for (size_t i = 0; i < out.size(); i++)
        out[i] ^= k[i % 4] + static_cast<uint8_t>(i * 41);

    return out;
}

static std::vector<uint8_t> read(const char* path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return {};

    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

static bool named(const std::string& path, const char* file) {
    auto n = std::strlen(file);
    return path.size() >= n && path.compare(path.size() - n, n, file) == 0;
}

std::string env() {
    return R"(
    local rGame = game
    local env = shared.__ENV or _G.__ENV or {}
    local WebSocket = env.WebSocket
    local websocket = env.websocket
    local request = env.request
    local HttpGet = env.HttpGet
    local http = env.http
    local http_request = env.http_request
    local getgenv = env.getgenv
    local identifyexecutor = env.identifyexecutor
    local gethui = env.gethui
    local iscclosure = env.iscclosure
    local loadstring = env.loadstring
    local getscriptbytecode = env.getscriptbytecode
    local getscripthash = env.getscripthash
    local isscriptable = env.isscriptable
    local setscriptable = env.setscriptable
    local base64 = env.base64
    local base64encode = env.base64encode
    local base64decode = env.base64decode
    local base64_encode = env.base64_encode
    local base64_decode = env.base64_decode
    local lz4compress = env.lz4compress
    local lz4decompress = env.lz4decompress
    local crypt = env.crypt
    local readfile = env.readfile
    local getcustomasset = env.getcustomasset
    local writefile = env.writefile
    local isfile = env.isfile
    local isfolder = env.isfolder
    local makefolder = env.makefolder
    local mouse1click = env.mouse1click
    local mouse1press = env.mouse1press
    local mouse1release = env.mouse1release
    local mouse2click = env.mouse2click
    local mouse2press = env.mouse2press
    local mouse2release = env.mouse2release
    local mousemoveabs = env.mousemoveabs
    local mousemoverel = env.mousemoverel
    local mousescroll = env.mousescroll
    local isrbxactive = env.isrbxactive
    local isgameactive = env.isrbxactive
    local game = env.game or rGame
    local Drawing = env.Drawing
)";
}

std::vector<uint8_t> packageText(const std::string& src, std::string* error) {
    auto text = src;
    text += R"(
    return setmetatable({}, {
        __index = function()
            return function() end
        end,
    })
    )";

    auto bc = compile(text);
    if (bc.empty() || bc[0] == '\0') {
        auto message = bc.empty() ? "compile failed" : bc.c_str() + 1;
        if (error)
            *error = message;
        std::cerr << message << '\n';
        return {};
    }

    if (bc.size() < 1024)
        bc.resize(1024);

    signing::signer signer;
    auto out = signer.sign({reinterpret_cast<const uint8_t*>(bc.data()), bc.size()});
    if (!signer.verify(out))
        return {};

    return compress(out);
}

std::vector<uint8_t> package(const std::string& path) {
    if (path.size() <= 5 || path.compare(path.size() - 5, 5, ".luau") != 0)
        return read(path.c_str());

    std::ifstream file(path);
    if (!file)
        return {};

    std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    if (text.empty())
        return {};

    if (named(path, "init.luau") || named(path, "bridge.luau"))
        return packageText(text);
    return packageSource(std::move(text));
}

std::vector<uint8_t> packageSource(std::string text) {
    {
        auto boot = read(SCRIPTS "/internal/init.luau");
        auto lz4 = read(SCRIPTS "/internal/libs/lz4lib.luau");
        auto hashes = read(SCRIPTS "/internal/libs/hashlib.luau");
        auto drawing = read(SCRIPTS "/internal/libs/drawinglib.luau");
        if (boot.empty() || lz4.empty() || hashes.empty() || drawing.empty())
            return {};

        auto source = std::move(text);

        auto library = [](const char* name, const std::vector<uint8_t>& contents) {
            return "local function " + std::string(name) + "()\n" +
                std::string(contents.begin(), contents.end()) + "\nend\n";
        };

        text = library("lz4Lib", lz4);
        text += library("hashLib", hashes);
        text += library("drawingLib", drawing);
        text += "local lz4 = lz4Lib()\n";
        text += std::string(boot.begin(), boot.end()) + "\n" + env();
        text += R"(
        local parent = getfenv(1)

        local scriptEnv = setmetatable({}, {
            __index = function(_, key)
                local value = env[key]

                if value ~= nil then
                    return value
                end

                return parent[key]
            end,
            __newindex = parent,
        })

        env.__envs[scriptEnv] = true
        setfenv(1, scriptEnv)
        local previous = getfenv(0)
        setfenv(0, scriptEnv)

        local function run(...)
            -- scriptDih </3
        )";
            text += source;
            text += R"(
        end

        local result = table.pack(pcall(run))
        setfenv(0, previous)

        if not result[1] then
            error(result[2], 0)
        end
    )";
    }

    return packageText(text);
}

}
