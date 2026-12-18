// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/core/json.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>

namespace vier {
namespace {

struct Parser {
    const std::string& s;
    std::size_t i = 0;
    std::string* error = nullptr;
    bool fail(const char* msg) {
        if (error) *error = std::string(msg) + " at offset " + std::to_string(i);
        return false;
    }
    void ws() { while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i; }
    bool consume(char c) { ws(); if (i < s.size() && s[i] == c) { ++i; return true; } return false; }
    bool expect(char c) { if (consume(c)) return true; return fail("expected punctuation"); }

    bool parseString(std::string& out) {
        if (i >= s.size() || s[i] != '"') return fail("expected string");
        ++i;
        out.clear();
        while (i < s.size()) {
            char c = s[i++];
            if (c == '"') return true;
            if (c == '\\') {
                if (i >= s.size()) return fail("bad escape");
                char e = s[i++];
                switch (e) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        if (i + 4 > s.size()) return fail("bad \\u escape");
                        unsigned cp = 0;
                        for (int k = 0; k < 4; ++k) {
                            char h = s[i++];
                            cp <<= 4;
                            if (h >= '0' && h <= '9') cp += static_cast<unsigned>(h - '0');
                            else if (h >= 'a' && h <= 'f') cp += static_cast<unsigned>(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') cp += static_cast<unsigned>(h - 'A' + 10);
                            else return fail("bad hex digit");
                        }
                        if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                            i += 2;
                            unsigned lo = 0;
                            for (int k = 0; k < 4; ++k) {
                                char h = s[i++];
                                lo <<= 4;
                                if (h >= '0' && h <= '9') lo += static_cast<unsigned>(h - '0');
                                else if (h >= 'a' && h <= 'f') lo += static_cast<unsigned>(h - 'a' + 10);
                                else if (h >= 'A' && h <= 'F') lo += static_cast<unsigned>(h - 'A' + 10);
                                else return fail("bad hex digit");
                            }
                            if (lo >= 0xDC00 && lo <= 0xDFFF) cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        }
                        if (cp < 0x80) out += static_cast<char>(cp);
                        else if (cp < 0x800) {
                            out += static_cast<char>(0xC0 | (cp >> 6));
                            out += static_cast<char>(0x80 | (cp & 0x3F));
                        } else if (cp < 0x10000) {
                            out += static_cast<char>(0xE0 | (cp >> 12));
                            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                            out += static_cast<char>(0x80 | (cp & 0x3F));
                        } else {
                            out += static_cast<char>(0xF0 | (cp >> 18));
                            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
                            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                            out += static_cast<char>(0x80 | (cp & 0x3F));
                        }
                        break;
                    }
                    default: return fail("unknown escape");
                }
            } else {
                out += c;
            }
        }
        return fail("unterminated string");
    }

    bool parseValue(Json& out) {
        ws();
        if (i >= s.size()) return fail("unexpected end");
        char c = s[i];
        if (c == '{') {
            ++i;
            Json::Object obj;
            ws();
            if (consume('}')) { out = Json(std::move(obj)); return true; }
            while (true) {
                ws();
                std::string key;
                if (!parseString(key)) return false;
                if (!expect(':')) return false;
                Json val;
                if (!parseValue(val)) return false;
                obj.emplace_back(std::move(key), std::move(val));
                ws();
                if (consume('}')) break;
                if (!expect(',')) return false;
            }
            out = Json(std::move(obj));
            return true;
        }
        if (c == '[') {
            ++i;
            Json::Array arr;
            ws();
            if (consume(']')) { out = Json(std::move(arr)); return true; }
            while (true) {
                Json val;
                if (!parseValue(val)) return false;
                arr.push_back(std::move(val));
                ws();
                if (consume(']')) break;
                if (!expect(',')) return false;
            }
            out = Json(std::move(arr));
            return true;
        }
        if (c == '"') {
            std::string str;
            if (!parseString(str)) return false;
            out = Json(std::move(str));
            return true;
        }
        if (s.compare(i, 4, "true") == 0) { i += 4; out = Json(true); return true; }
        if (s.compare(i, 5, "false") == 0) { i += 5; out = Json(false); return true; }
        if (s.compare(i, 4, "null") == 0) { i += 4; out = Json(nullptr); return true; }
        // Number.
        std::size_t start = i;
        if (i < s.size() && (s[i] == '-' || s[i] == '+')) ++i;
        bool isDouble = false;
        while (i < s.size() && (std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '.' || s[i] == 'e' ||
                                s[i] == 'E' || s[i] == '-' || s[i] == '+')) {
            if (s[i] == '.' || s[i] == 'e' || s[i] == 'E') isDouble = true;
            ++i;
        }
        if (start == i) return fail("bad value");
        std::string tok = s.substr(start, i - start);
        try {
            if (!isDouble) {
                out = Json(static_cast<std::int64_t>(std::stoll(tok)));
            } else {
                out = Json(std::stod(tok));
            }
        } catch (...) {
            try { out = Json(std::stod(tok)); } catch (...) { return fail("bad number"); }
        }
        return true;
    }
};

void writeEscaped(const std::string& s, std::string& out) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else out += static_cast<char>(c);
        }
    }
    out += '"';
}

void padTo(std::string& out, int indent, int level) {
    if (indent > 0) out.append(static_cast<std::size_t>(level * indent), ' ');
}

void writeValue(const Json& v, std::string& out, int indent, int level) {
    auto nl = [&]() { if (indent > 0) out += '\n'; };
    switch (v.type()) {
        case Json::Type::Null: out += "null"; break;
        case Json::Type::Bool: out += v.asBool() ? "true" : "false"; break;
        case Json::Type::Int: out += std::to_string(v.asInt()); break;
        case Json::Type::Double: {
            double d = v.asDouble();
            if (!std::isfinite(d)) { out += "0"; break; }
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%.17g", d);
            out += buf;
            break;
        }
        case Json::Type::String: writeEscaped(v.asString(), out); break;
        case Json::Type::Array: {
            const auto& a = v.asArray();
            if (a.empty()) { out += "[]"; break; }
            out += '['; nl();
            for (std::size_t k = 0; k < a.size(); ++k) {
                padTo(out, indent, level + 1);
                writeValue(a[k], out, indent, level + 1);
                if (k + 1 < a.size()) out += ',';
                nl();
            }
            padTo(out, indent, level);
            out += ']';
            break;
        }
        case Json::Type::Object: {
            const auto& o = v.asObject();
            if (o.empty()) { out += "{}"; break; }
            out += '{'; nl();
            for (std::size_t k = 0; k < o.size(); ++k) {
                padTo(out, indent, level + 1);
                writeEscaped(o[k].first, out);
                out += indent > 0 ? ": " : ":";
                writeValue(o[k].second, out, indent, level + 1);
                if (k + 1 < o.size()) out += ',';
                nl();
            }
            padTo(out, indent, level);
            out += '}';
            break;
        }
    }
}

} // namespace

std::optional<Json> parseJson(const std::string& text, std::string* error) {
    Parser p{text, 0, error};
    Json out;
    if (!p.parseValue(out)) return std::nullopt;
    p.ws();
    if (p.i != text.size()) {
        if (error) *error = "trailing characters at offset " + std::to_string(p.i);
        return std::nullopt;
    }
    return out;
}

std::string stringifyJson(const Json& v, int indent) {
    std::string out;
    writeValue(v, out, indent, 0);
    return out;
}

} // namespace vier
