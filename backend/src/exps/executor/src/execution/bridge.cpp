#include "dm.hpp"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <unistd.h>

constexpr const char* bridge = SCRIPTS "/internal/bridge.luau";

static script::uptr findYeen(const script::Data& data) {
    return instance::findFirstChild(data.game, "CoreGui.RobloxGui.YEEN");
}

static bool fire(const std::vector<uint8_t>& bytes) {
    script::Data data{};
    script::Saved saved{};
    if (bytes.empty() || !script::open(data))
        return false;

    auto bridge = findYeen(data);
    if (!memory::valid(bridge) || !script::swap(data, script::donor(data), bytes, saved))
        return false;

    auto value = memory::read<int32_t>(bridge + Offsets::IntValue::Value);
    memory::write<int32_t>(bridge + Offsets::IntValue::Value, value + 1);

    for (int i = 0; i < 200 && script::fresh(saved.inst); i++)
        usleep(50000);

    bool sent = !script::fresh(saved.inst);
    usleep(50000);
    script::rst(saved);

    return sent;
}

static bool install() {
    auto bytes = script::package(bridge);
    script::Data data{};
    script::Saved saved{};
    if (bytes.empty() || !script::open(data))
        return false;

    if (!script::swap(data, script::donor(data), bytes, saved))
        return false;

    script::uptr yeen = 0;
    for (int i = 0; i < 250 && !memory::valid(yeen); i++) {
        if (i % 5 == 0)
            input::tap(0x35); // escape

        yeen = findYeen(data);

        usleep(100000);
    }
    if (memory::valid(yeen))
        input::tap(0x35); // escape

    script::rst(saved);
    return memory::valid(yeen);
}

static std::string quote(const std::string& text) {
    for (int count = 0; count < 16; count++) {
        auto close = "]" + std::string(count, '=') + "]";
        if (text.find(close) == std::string::npos)
            return "[" + std::string(count, '=') + "[" + text + close;
    }
    return "[[" + text + "]]";
}

static std::string valuestr(script::uptr inst) {
    auto text = memory::readString(inst + Offsets::IntValue::Value, 0x1000000);
    if (!text.empty())
        return text;

    auto address = memory::read<script::uptr>(inst + Offsets::IntValue::Value);
    if (memory::valid(address))
        return memory::readString(address, 0x1000000);
    return {};
}

static std::string readchunks(const script::Data& data, const char* countPath, const char* folderPath) {
    auto count = instance::findFirstChild(data.game, countPath);
    auto folder = instance::findFirstChild(data.game, folderPath);
    if (!memory::valid(count) || !memory::valid(folder))
        return {};

    auto total = memory::read<int32_t>(count + Offsets::IntValue::Value);
    if (total <= 0 || total > 64)
        return {};

    std::string out;
    out.reserve(static_cast<size_t>(total) * 180000);

    for (int i = 1; i <= total; i++) {
        auto part = instance::findFirstChild(folder, std::to_string(i));
        if (!memory::valid(part))
            return {};

        auto text = valuestr(part);
        if (text.empty() || text.size() > 180000 || (i < total && text.size() != 180000))
            return {};

        out += text;
    }
    return out;
}

static std::string luastr(const std::string& text) {
    std::string out = "\"";
    for (unsigned char byte : text) {
        switch (byte) {
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (byte < 0x20 || byte >= 0x7f) {
                char value[8];
                snprintf(value, sizeof(value), "\\%03u", byte);
                out += value;
            } else {
                out += static_cast<char>(byte);
            }
        }
    }
    out += "\"";
    return out;
}

static void replace(std::string& text, const char* marker, const std::string& value) {
    auto pos = text.find(marker);
    if (pos != std::string::npos)
        text.replace(pos, std::strlen(marker), value);
}

static std::string envScript(const std::string& text) {
    return "local e = shared.__ENV or _G.__ENV\n" + text;
}

static std::string httpres(const script::http::Response& response, int id) {
    std::string text = R"(
    if not e then
        return
    end

    e.__httpres = {
    )";
    text += std::string("Success=") + (response.ok ? "true" : "false") + ",\n";
    text += "StatusCode=" + std::to_string(response.status) + ",\n";
    text += "StatusMessage=" + luastr(response.message.empty() && response.ok ? "OK" : response.message) + ",\n";
    text += "Headers={";

    bool first = true;
    for (const auto& [key, value] : response.headers) {
        if (!first)
            text += ",";

        first = false;
        text += "[" + luastr(key) + "]=" + luastr(value);
    }

    text += "},\nBody=" + luastr(response.body) + ",\n}\n";
    text += "e.__httpid=" + std::to_string(id) + "\n";
    return envScript(text);
}

static void httpError(const std::string& message, int id) {
    std::string text = R"(
    if e then
        e.__httperr = $message
        e.__httpid = $id
    end
    )";

    replace(text, "$id", std::to_string(id));
    replace(text, "$message", quote(message));
    fire(script::packageText(envScript(text)));
}

static void httpRequest(script::Data& data, int id) {
    auto json = readchunks(data, "CoreGui.RobloxGui.Seraph.HTTP.Count", "CoreGui.RobloxGui.Seraph.HTTP.Request");
    if (json.empty()) {
        httpError("empty request", id);
        return;
    }

    script::http::Request request;
    if (!script::http::parse(json, request)) {
        httpError("invalid request", id);
        return;
    }

    script::http::Response response;
    if (request.url == "seraph://focus") {
        response.body = script::http::focused(memory::machPid()) ? "true" : "false";
        response.ok = true;
        response.status = 200;
    } else if (request.url == "seraph://websocket") {
        auto action = request.headers["Action"];
        int socket = 0;
        try {
            socket = std::stoi(request.headers["Id"]);
        } catch (...) {
        }
        if (action == "connect") {
            socket = script::websocket::connect(request.body);
            response.body = std::to_string(socket);
            response.ok = socket != 0;
        } else if (action == "send") {
            std::string data;
            response.ok = script::http::unbase64(request.body, data) && script::websocket::send(socket, data);
        } else if (action == "close") {
            script::websocket::close(socket);
            response.ok = true;
        }
        response.status = response.ok ? 200 : 0;
    } else if (request.url == "seraph://workspace") {
        response = script::http::workspace(request);
    } else if (request.url == "seraph://asset") {
        response.body = script::http::customasset(request.body, request.headers["Extension"], request.headers["Path"]);
        response.ok = !response.body.empty();
        response.status = response.ok ? 200 : 0;
    } else {
        response = script::http::request(request);
    }
    if (request.url != "seraph://workspace" && !response.ok && response.status == 0 && response.message.empty())
        response.message = "request failed";
    fire(script::packageText(httpres(response, id)));
}

static void readBytecode(script::Data& data, int id) {
    auto ref = instance::findFirstChild(data.game, "CoreGui.RobloxGui.Seraph.Bytecode.Script");
    auto mode = instance::findFirstChild(data.game, "CoreGui.RobloxGui.Seraph.Bytecode.Mode");
    auto inst = memory::valid(ref) ? memory::read<script::uptr>(ref + Offsets::ObjectValue::Value) : 0;
    auto hash = memory::valid(mode) && memory::read<int32_t>(mode + Offsets::IntValue::Value);
    auto bytes = memory::valid(inst) ? (hash ? script::getscripthash(inst) : script::getbytecode(inst)) : std::string{};
    auto value = bytes.empty() ? "nil" : luastr(bytes);
    std::string text = R"(
    if e then
        e.__bytecode = $value
        e.__byteid = $id
    end
    )";

    replace(text, "$id", std::to_string(id));
    replace(text, "$value", value);
    fire(script::packageText(envScript(text)));
}

static void scriptable(script::Data& data, int id) {
    auto ref = instance::findFirstChild(data.game, "CoreGui.RobloxGui.Seraph.Property.Instance");
    auto name = instance::findFirstChild(data.game, "CoreGui.RobloxGui.Seraph.Property.Name");
    auto mode = instance::findFirstChild(data.game, "CoreGui.RobloxGui.Seraph.Property.Mode");
    auto inst = memory::valid(ref) ? memory::read<script::uptr>(ref + Offsets::ObjectValue::Value) : 0;
    auto prop = memory::valid(inst) && memory::valid(name) ? instance::property(inst, valuestr(name)) : 0;
    auto previous = false;
    uint16_t flags = 0;
    int32_t requested = -2;
    auto validRequest = memory::valid(mode) && memory::read(mode + Offsets::IntValue::Value, &requested, sizeof(requested)) &&
        requested >= -1 && requested <= 1;
    auto found = validRequest && memory::valid(prop) &&
        memory::read(prop + Offsets::Property::Scriptable, &flags, sizeof(flags));

    if (found) {
        previous = flags & Offsets::Property::ScriptableBit;

        if (requested >= 0) {
            auto updated = flags;
            if (requested)
                updated |= Offsets::Property::ScriptableBit;
            else
                updated &= ~Offsets::Property::ScriptableBit;

            if (updated != flags)
                found = memory::write(prop + Offsets::Property::Scriptable, updated);
        }
    }

    auto value = found ? (previous ? "true" : "false") : "nil";
    std::string text = R"(
    if e then
        e.__scriptable = $value
        e.__scriptableid = $id
    end
    )";

    replace(text, "$id", std::to_string(id));
    replace(text, "$value", value);
    fire(script::packageText(envScript(text)));
}

static std::string loadError(const std::string& guard, const std::string& message, int id) {
    auto text = guard + "e.__loaderr = " + quote(message) + "\n";
    text += "e.__loadid = " + std::to_string(id) + "\n";
    return text;
}

static std::string loadMessage(const std::string& source, const std::string& prefix, std::string error) {
    auto sourceError = script::syntax(source);
    if (!sourceError.empty())
        return sourceError;

    if (error.starts_with(':')) {
        auto end = error.find(':', 1);
        if (end != std::string::npos && error.find_first_not_of("0123456789", 1) == end) {
            auto line = std::stoi(error.substr(1, end - 1));
            auto offset = std::count(prefix.begin(), prefix.end(), '\n');
            return ":" + std::to_string(std::max(1, line - static_cast<int>(offset))) + error.substr(end);
        }
    }

    return error.empty() ? "package failed" : error;
}

static void loadSource(script::Data& data, int id) {
    std::string guard = R"(
    if not e or e.__loadpending ~= $id then
        return
    end
    )";
    replace(guard, "$id", std::to_string(id));
    guard = envScript(guard);
    auto text = readchunks(data, "CoreGui.RobloxGui.Seraph.Load.Count", "CoreGui.RobloxGui.Seraph.Load.Source");
    if (text.empty()) {
        fire(script::packageText(loadError(guard, "empty source", id)));
        return;
    }
    std::string error;

    auto prefix = guard + R"(
    e.__loadchunk = function(...)
        local previous = getfenv(0)
        setfenv(0, getfenv(1))

        local function run(...)
    )";
    prefix += script::env();
    prefix += "\nlocal getgenv = getfenv().getgenv\n";

    std::string suffix = R"(
        end

        local result = table.pack(pcall(run, ...))
        setfenv(0, previous)

        if not result[1] then
            error(result[2], 0)
        end

        return table.unpack(result, 2, result.n)
    end

    e.__loadid = $id
    )";
    replace(suffix, "$id", std::to_string(id));

    auto bytes = script::packageText(prefix + text + suffix, &error);
    if (bytes.empty())
        bytes = script::packageText(loadError(guard, loadMessage(text, prefix, error), id));

    if (bytes.empty())
        return;

    fire(bytes);
}

static void websocketEvent(const script::websocket::Event& event) {
    std::string text = R"(
    if e and e.__wsEvent then
        e.__wsEvent($id, $type, $data)
    end
    )";

    replace(text, "$id", std::to_string(event.id));
    replace(text, "$type", luastr(event.type));
    replace(text, "$data", luastr(event.data));
    fire(script::packageText(envScript(text)));
}

static void runBridge() {
    script::Data data{};
    if (!script::open(data))
        return;
    auto game = data.game;
    auto handle = api::current() ? std::atomic_load(&api::current()->handle) : nullptr;

    script::Bridge current{};
    if (!script::findBridge(data.game, current))
        return;

    int32_t lastLoad = 0;
    int32_t lastHttp = 0;
    int32_t lastByte = 0;
    int32_t lastScriptable = 0;
    auto idle = std::chrono::steady_clock::now();

    auto run = [&](int32_t id, int32_t& last, auto handler) {
        if (id == last)
            return;

        last = id;
        handler(data, id);
        idle = std::chrono::steady_clock::now();
    };

    while (api::current() || script::websocket::active() || std::chrono::steady_clock::now() - idle < std::chrono::seconds(180)) {
        if (api::current()) {
            if (!api::ready() || std::atomic_load(&api::current()->handle) != handle)
                return;
        }
        if (!script::open(data) || data.game != game)
            return;
        if (api::current()) {
            std::string source;
            if (api::nextScript(source)) {
                fire(script::packageSource(source));
                idle = std::chrono::steady_clock::now();
            }
        }
        for (const auto& event : script::websocket::events()) {
            websocketEvent(event);
            idle = std::chrono::steady_clock::now();
        }

        if (!script::findBridge(data.game, current))
            return;

        auto load = memory::read<int32_t>(current.load + Offsets::IntValue::Value);
        auto http = memory::read<int32_t>(current.http + Offsets::IntValue::Value);
        auto byte = memory::read<int32_t>(current.byte + Offsets::IntValue::Value);
        auto property = memory::read<int32_t>(current.scriptable + Offsets::IntValue::Value);

        if (load == lastLoad && http == lastHttp && byte == lastByte && property == lastScriptable) {
            usleep(50000);
            continue;
        }

        run(http, lastHttp, httpRequest);
        run(load, lastLoad, loadSource);
        run(byte, lastByte, readBytecode);
        run(property, lastScriptable, scriptable);
    }
}

namespace script {

void runApi() {
    uptr game = 0;
    std::shared_ptr<api::Attachment> handle;
    while (true) {
        Data data{};
        if (!api::ready() || !open(data)) {
            usleep(250000);
            continue;
        }

        auto current = std::atomic_load(&api::current()->handle);
        Bridge bridge{};
        std::string source;
        if (!api::nextScript(source)) {
            if (game == data.game && current == handle && findBridge(data.game, bridge)) {
                runBridge();
                continue;
            }
            usleep(50000);
            continue;
        }
        auto bytes = packageSource(source);
        bool sent = !bytes.empty() && open(data);
        if (sent && !memory::valid(findYeen(data)))
            sent = install() && open(data);
        sent = sent && fire(bytes);
        if (sent) {
            game = data.game;
            handle = current;
            runBridge();
        }
    }
}


}

