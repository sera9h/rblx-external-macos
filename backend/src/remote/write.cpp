#include "dm.hpp"
#include "remote.hpp"
#include "Luau/PrettyPrinter.h"

#include <vector>
#include <algorithm>
#include <cstring>
#include <map>
#include <cmath>
#include <utility>
#include <cstdio>
#include <string_view>
#include <array>
#include <iterator>
#include <cstdlib>
#include <sstream>

namespace remote::format {

using decode::Value;

namespace {

const std::map<std::string, std::string> nativeCtors = {
    {"Vector2", "Vector2.new"},
    {"Vector3", "Vector3.new"},
    {"Color3", "Color3.new"},
    {"Color3uint8", "Color3.new"},
    {"Vector2int16", "Vector2int16.new"},
    {"Vector3int16", "Vector3int16.new"},
    {"CoordinateFrame", "CFrame.new"},
    {"Rect2D", "Rect.new"},
    {"UDim", "UDim.new"}
};

const std::pair<structs::EventKind, const char*> labels[] = {
    {structs::EventKind::FireServer, "OUT FireServer"},
    {structs::EventKind::OnClientEvent, "IN OnClientEvent"},
    {structs::EventKind::UnreliableFireServer, "OUT Unreliable:FireServer"},
    {structs::EventKind::UnreliableOnClientEvent, "IN Unreliable:OnClientEvent"},
    {structs::EventKind::InvokeServer, "OUT InvokeServer"},
    {structs::EventKind::OnClientInvoke, "IN OnClientInvoke"},
    {structs::EventKind::InvokeServerReturn, "IN InvokeServer Return"},
    {structs::EventKind::InvokeServerError, "IN InvokeServer Error"}
};

std::string quote(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    for (unsigned char c : s) {
        if (c == '\\')
            out += "\\\\";
        else if (c == '"')
            out += "\\\"";
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else if (c == '\t')
            out += "\\t";
        else if (c >= 32 && c <= 126)
            out.push_back((char)c);
        else {
            char e[8];
            std::snprintf(e, sizeof(e), "\\%03u", c);
            out += e;
        }
    }
    out.push_back('"');
    return out;
}

std::string num(double v, const char* fmt = "%.17g") {
    if (std::isnan(v))
        return "0/0";

    if (std::isinf(v))
        return v < 0 ? "-math.huge" : "math.huge";
    char buf[64];
    std::snprintf(buf, sizeof(buf), fmt, v);
    return buf;
}

std::string numf(float v) {
    return num((double)v, "%.9g");
}

std::string hex(const uint8_t* bytes, size_t n) {
    static constexpr char tbl[] = "0123456789abcdef";
    std::string out;
    out.reserve(n * 2);
    for (size_t i = 0; i < n; ++i) {
        out.push_back(tbl[bytes[i] >> 4]);
        out.push_back(tbl[bytes[i] & 0x0f]);
    }

    return out;
}

std::vector<std::string> split(const std::string& s, const char* delims) {
    auto isDelim = [&](char c) {
        for (const char* d = delims; *d; ++d) {
            if (*d == c)
                return true;
        }

        return false;
    };

    std::vector<std::string> out;
    size_t i = 0, n = s.size();
    while (i < n) {
        while (i < n && isDelim(s[i]))
            ++i;
        const size_t start = i;
        while (i < n && !isDelim(s[i]))
            ++i;
        if (i > start)
            out.emplace_back(s.substr(start, i - start));
    }

    return out;
}

std::string join(const std::vector<std::string>& t, size_t from, size_t count) {
    std::string out;
    for (size_t i = from; i < t.size() && i < from + count; ++i) {
        if (!out.empty())
            out += ", ";
        out += t[i];
    }

    return out;
}



std::string enumSet(const std::string& data, const char* ctor, const char* enumType) {
    std::string args;
    for (const auto& item : split(data, ", ")) {
        if (!args.empty())
            args += ", ";
        args += std::string("Enum.") + enumType + "." + item;
    }

    return std::string(ctor) + "(" + args + ")";
}

std::string region3(const std::string& data) {
    const auto values = split(data, ";, ");
    if (values.size() < 15)
        return {};

    const double x = std::strtod(values[0].c_str(), nullptr);
    const double y = std::strtod(values[1].c_str(), nullptr);
    const double z = std::strtod(values[2].c_str(), nullptr);
    const double sx = std::strtod(values[12].c_str(), nullptr);
    const double sy = std::strtod(values[13].c_str(), nullptr);
    const double sz = std::strtod(values[14].c_str(), nullptr);

    const std::string min = "Vector3.new(" + num(x - sx / 2) + ", " + num(y - sy / 2) + ", " + num(z - sz / 2) + ")";
    const std::string max = "Vector3.new(" + num(x + sx / 2) + ", " + num(y + sy / 2) + ", " + num(z + sz / 2) + ")";
    return "Region3.new(" + min + ", " + max + ")";
}

std::string numberSequence(const std::string& data) {
    const auto values = split(data, " ");
    std::string points;
    for (size_t i = 0; i + 3 <= values.size(); i += 3) {
        if (!points.empty())
            points += ", ";
        points += "NumberSequenceKeypoint.new(" + join(values, i, 3) + ")";
    }

    return "NumberSequence.new({" + points + "})";
}

std::string numberPoint(const std::string& data) {
    const auto values = split(data, " ");
    if (values.size() < 3)
        return {};

    return "NumberSequenceKeypoint.new(" + join(values, 0, 3) + ")";
}

std::string colorSequence(const std::string& data) {
    const auto values = split(data, " ");
    std::string points;
    for (size_t i = 0; i + 5 <= values.size(); i += 5) {
        if (!points.empty())
            points += ", ";
        points += "ColorSequenceKeypoint.new(" + values[i] + ", Color3.new(" + join(values, i + 1, 3) + "))";
    }

    return "ColorSequence.new({" + points + "})";
}

std::string colorPoint(const std::string& data) {
    const auto values = split(data, " ");
    if (values.size() < 4)
        return {};

    const std::string color = join(values, 1, 3);
    return "ColorSequenceKeypoint.new(" + values[0] + ", Color3.new(" + color + "))";
}

std::string tweenInfo(const std::string& data) {
    std::string time = "0";
    std::string delay = "0";
    std::string repeatCount = "0";
    std::string reverses = "false";
    std::string direction = "Out";
    std::string style = "Linear";

    for (const auto& item : split(data, " ")) {
        const auto colon = item.find(':');
        if (colon == std::string::npos)
            continue;

        const std::string name = item.substr(0, colon);
        const std::string val = item.substr(colon + 1);
        if (name == "Time")
            time = val;
        else if (name == "DelayTime")
            delay = val;
        else if (name == "RepeatCount")
            repeatCount = val;
        else if (name == "Reverses")
            reverses = (val == "True" || val == "true") ? "true" : "false";
        else if (name == "EasingDirection")
            direction = val;
        else if (name == "EasingStyle")
            style = val;
    }

    std::string out = "TweenInfo.new(" + time;
    out += ", Enum.EasingStyle." + style;
    out += ", Enum.EasingDirection." + direction;
    out += ", " + repeatCount;
    out += ", " + reverses;
    out += ", " + delay + ")";
    return out;
}

std::string format(const std::string& source) {
    const auto result = Luau::prettyPrint(source);
    return result.parseError.empty() ? result.code : source;
}

}

Writer::Writer(uintptr_t base, Enums& enums) : base(base), enums(enums) {}

const char* Writer::kind(structs::EventKind kind) {


    for (const auto& [value, label] : labels) {
        if (value == kind)
            return label;
    }

    return "UNKNOWN";
}

std::string Writer::path(const std::vector<std::string>& segs) const {
    if (segs.empty())
        return {};

    std::string expr = "game";
    for (size_t i = 0; i < segs.size(); ++i) {
        if (i == 0 && services::isService(segs[i]))
            expr = "game:GetService(" + quote(segs[i]) + ")";
        else
            expr += Enums::index(segs[i]);
    }

    return expr;
}

std::string Writer::livePath(uintptr_t ptr) const {
    if (!memory::valid(ptr))
        return {};

    std::vector<std::string> rev;
    uintptr_t cur = ptr;
    for (size_t depth = 0; cur && depth < 48; ++depth) {
        if (instance::className(cur) == "DataModel") {
            std::vector<std::string> segs(rev.rbegin(), rev.rend());
            return path(segs);
        }

        const auto name = instance::name(cur);
        if (name.empty())
            return {};
        rev.push_back(name);
        cur = instance::parent(cur);
    }

    return {};
}

std::string Writer::native(const Value& value) {
    const std::string& data = value.bytes;
    const std::string type = enums.typeName(value.type);
    const auto ctor = nativeCtors.find(type);
    std::string out;

    if (ctor != nativeCtors.end()) {
        out = ctor->second + "(" + data + ")";
    } else if (type == "BrickColor") {
        out = "BrickColor.new(" + quote(data) + ")";
    } else if (type == "NumberRange") {
        const auto values = split(data, " ");
        out = "NumberRange.new(" + join(values, 0, values.size()) + ")";
    } else if (type == "UDim2") {
        const auto values = split(data, "{}, ");
        out = "UDim2.new(" + join(values, 0, 4) + ")";
    } else if (type == "Ray") {
        const auto values = split(data, "{}, ");
        const std::string origin = join(values, 0, 3);
        const std::string direction = join(values, 3, 3);
        out = "Ray.new(Vector3.new(" + origin + "), Vector3.new(" + direction + "))";
    } else if (type == "Region3int16") {
        const auto values = split(data, ";, ");
        const std::string min = join(values, 0, 3);
        const std::string max = join(values, 3, 3);
        out = "Region3int16.new(Vector3int16.new(" + min + "), Vector3int16.new(" + max + "))";
    } else if (type == "Region3") {
        out = region3(data);
    } else if (type == "NumberSequence") {
        out = numberSequence(data);
    } else if (type == "NumberSequenceKeypoint") {
        out = numberPoint(data);
    } else if (type == "ColorSequence") {
        out = colorSequence(data);
    } else if (type == "ColorSequenceKeypoint") {
        out = colorPoint(data);
    } else if (type == "PhysicalProperties") {
        const auto values = split(data, ", ");
        out = "PhysicalProperties.new(" + join(values, 0, 5) + ")";
    } else if (type == "TweenInfo") {
        out = tweenInfo(data);
    } else if (type == "Axes") {
        out = enumSet(data, "Axes.new", "Axis");
    } else if (type == "Faces") {
        out = enumSet(data, "Faces.new", "NormalId");
    } else if (type == "DateTime") {
        out = "DateTime.fromUnixTimestampMillis(" + (data.empty() ? "0" : data) + ")";
    }

    if (!out.empty())
        return out;
    if (!type.empty() && isIdent(data))
        return "Enum." + type + "." + data;
    return data.empty() ? "nil" : quote(data);
}

std::string Writer::value(const Value& v, int indent) {
    switch (v.tag) {
    case structs::ValueTag::Nil:
        return "nil";
    case structs::ValueTag::Bool:
        return v.flag > 1 ? "nil" : v.boolean ? "true" : "false";
    case structs::ValueTag::Int32:
        return std::to_string(v.i32);
    case structs::ValueTag::Int64:
        return std::to_string(v.i64);
    case structs::ValueTag::Float:
        return numf(v.f32);
    case structs::ValueTag::Double:
        return num(v.f64);
    case structs::ValueTag::String:
        return quote(v.bytes);
    case structs::ValueTag::Buffer:
        return "buffer.fromstring(" + quote(v.bytes) + ")";

    case structs::ValueTag::Instance:
    case structs::ValueTag::ObjectRef: {
        if (v.object == 0)
            return "nil";
        const auto live = livePath((uintptr_t)v.object);
        if (!live.empty())
            return live;
        if (v.tag == structs::ValueTag::Instance && v.pathValid)
            return path(v.path);
        return "nil";
    }

    case structs::ValueTag::Array: {
        if (v.array.empty() && v.items == 0)
            return "{}";
        bool hasNil = false;
        for (const auto& item : v.array)
            if (item.tag == structs::ValueTag::Nil) {
                hasNil = true;
                break;
            }
        std::string out = "{";
        for (size_t i = 0; i < v.array.size(); ++i) {
            if (i > 0)
                out += ", ";
            if (hasNil)
                out += "[" + std::to_string(i + 1) + "] = ";
            out += value(v.array[i], indent + 1);
        }
        out.push_back('}');
        return out;
    }

    case structs::ValueTag::Dictionary: {
        if (v.dict.empty() && v.items == 0)
            return "{}";
        std::string out = "{";
        bool first = true;
        for (const auto& entry : v.dict) {
            if (!entry.valid)
                continue;
            if (!first)
                out += ", ";
            first = false;
            if (isIdent(entry.name))
                out += entry.name + " = ";
            else
                out += "[" + quote(entry.name) + "] = ";
            out += value(entry.value ? *entry.value : Value{}, indent + 1);
        }
        out.push_back('}');
        return out;
    }

    case structs::ValueTag::Unknown: {
        uint32_t val = 0;
        std::memcpy(&val, v.raw.data(), sizeof(val));
        const auto e = enums.enumValue((uintptr_t)v.type, val);
        return e.empty() ? "nil" : e;
    }

    case structs::ValueTag::Truncated:
        return "nil";
    case structs::ValueTag::Native:
        return native(v);
    }
    return "nil";
}

std::string Writer::rawValue(const Value& v, int indent) {
    const std::string pad((size_t)indent * 2, ' ');
    std::string summary = value(v, indent);

    if (v.tag == structs::ValueTag::Unknown) {
        uint32_t val = 0;
        std::memcpy(&val, v.raw.data(), sizeof(val));
        if (enums.enumValue((uintptr_t)v.type, val).empty()) {
            const auto name = enums.typeName((uintptr_t)v.type);
            const uint64_t rva = v.type >= base ? (v.type - base) : 0;
            char hdr[160];
            std::snprintf(hdr, sizeof(hdr), "unknown<%s> RVA=0x%llx raw=%s", name.empty() ? "?" : name.c_str(), (unsigned long long)rva, hex(v.raw.data(), 32).c_str());
            return pad + hdr;
        }
    }

    return pad + summary;
}

format::Event Writer::event(const decode::Event& ev, const Options& opts) {
    std::ostringstream os;
    const auto kind = static_cast<structs::EventKind>(ev.header.kind);

    std::string remote;
    remote = livePath((uintptr_t)ev.header.remotePtr);
    if (remote.empty() && ev.pathValid && !ev.path.empty())
        remote = path(ev.path);
    if (remote.empty()) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "remote_0x%llx", (unsigned long long)ev.header.remotePtr);
        remote = buf;
    }

    std::vector<std::string> exprs;
    exprs.reserve(ev.args.size());
    for (const auto& arg : ev.args)
        exprs.push_back(value(arg, 0));

    const bool outgoing = (kind == structs::EventKind::FireServer || kind == structs::EventKind::UnreliableFireServer || kind == structs::EventKind::InvokeServer);

    std::ostringstream code;
    auto emit = [&](const std::string& open, const std::string& close) {
        if (exprs.empty()) {
            code << "  " << open << (close.empty() ? "nil" : close) << '\n';
        } else if (opts.compact || (exprs.size() <= 2 && exprs[0].size() < 60)) {
            code << "  " << open;
            for (size_t i = 0; i < exprs.size(); ++i) {
                if (i > 0)
                    code << ", ";
                code << exprs[i];
            }
            code << close << '\n';
        } else {
            code << "  " << open << '\n';
            for (size_t i = 0; i < exprs.size(); ++i)
                code << "    " << exprs[i] << (i + 1 < exprs.size() ? "," : "") << '\n';
            code << "  " << close << '\n';
        }
    };

    if (outgoing) {
        const char* method = (kind == structs::EventKind::InvokeServer) ? "InvokeServer" : "FireServer";
        emit(remote + ":" + method + "(", ")");
    } else if (kind == structs::EventKind::InvokeServerReturn) {
        emit("local result = table.pack(", ")");
    } else if (kind == structs::EventKind::InvokeServerError) {
        emit("local err = table.pack(", ")");
    } else {
        emit("local args = table.pack(", ")");
    }

    os << format(code.str());

    return {ev.header.sequence, remote, Writer::kind(kind), os.str()};
}

}
