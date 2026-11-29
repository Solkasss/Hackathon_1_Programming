#include "Json.h"

#include <cmath>
#include <cstdio>

// ---------- Writer ----------

void jsonString(std::string& out, const std::string& text) {
    static const char* HEX = "0123456789abcdef";
    out += '"';
    for (std::string::size_type i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out += HEX[c >> 4];
                    out += HEX[c & 0x0F];
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
}

void jsonNumber(std::string& out, double value) {
    if (!std::isfinite(value)) {
        out += "null";
        return;
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.10g", value);
    out += buf;
}

void jsonVisitor(std::string& out, const Visitor& v) {
    out += "{\"id\":";
    out += std::to_string(v.id);
    out += ",\"name\":";
    jsonString(out, v.name);
    out += ",\"type\":";
    jsonString(out, typeToStr(v.type));
    out += ",\"hasDuration\":";
    out += v.hasDuration ? "true" : "false";
    out += ",\"duration\":";
    out += v.hasDuration ? std::to_string(v.duration) : "null";
    out += '}';
}

const char* resultCode(Result r) {
    switch (r) {
        case Result::OK:                 return "OK";
        case Result::QueuesEmpty:        return "QueuesEmpty";
        case Result::NoCurrent:          return "NoCurrent";
        case Result::NotWaiting:         return "NotWaiting";
        case Result::NameEmpty:          return "NameEmpty";
        case Result::NameTooLong:        return "NameTooLong";
        case Result::NameBadChars:       return "NameBadChars";
        case Result::DurationOutOfRange: return "DurationOutOfRange";
        case Result::NothingToReturn:    return "NothingToReturn";
        case Result::NoDurationData:     return "NoDurationData";
    }
    return "Unknown";
}

// ---------- Reader ----------

namespace {

struct Cursor {
    const std::string& s;
    std::string::size_type i;
};

void skipWs(Cursor& c) {
    while (c.i < c.s.size() &&
           (c.s[c.i] == ' ' || c.s[c.i] == '\t' || c.s[c.i] == '\n' || c.s[c.i] == '\r')) {
        ++c.i;
    }
}

bool hexValue(char ch, unsigned& v) {
    if (ch >= '0' && ch <= '9') { v = static_cast<unsigned>(ch - '0'); return true; }
    if (ch >= 'a' && ch <= 'f') { v = static_cast<unsigned>(ch - 'a' + 10); return true; }
    if (ch >= 'A' && ch <= 'F') { v = static_cast<unsigned>(ch - 'A' + 10); return true; }
    return false;
}

bool read4Hex(Cursor& c, unsigned& code) {
    if (c.i + 4 > c.s.size()) {
        return false;
    }
    code = 0;
    for (int k = 0; k < 4; ++k) {
        unsigned v = 0;
        if (!hexValue(c.s[c.i++], v)) {
            return false;
        }
        code = code * 16 + v;
    }
    return true;
}

void appendUtf8(std::string& out, unsigned cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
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
}

// Expects c.s[c.i] == '"'.
bool readString(Cursor& c, std::string& out) {
    out.clear();
    ++c.i;
    while (c.i < c.s.size()) {
        const char ch = c.s[c.i++];
        if (ch == '"') {
            return true;
        }
        if (static_cast<unsigned char>(ch) < 0x20) {
            return false;
        }
        if (ch != '\\') {
            out += ch;
            continue;
        }
        if (c.i >= c.s.size()) {
            return false;
        }
        const char esc = c.s[c.i++];
        switch (esc) {
            case '"':  out += '"';  break;
            case '\\': out += '\\'; break;
            case '/':  out += '/';  break;
            case 'b':  out += '\b'; break;
            case 'f':  out += '\f'; break;
            case 'n':  out += '\n'; break;
            case 'r':  out += '\r'; break;
            case 't':  out += '\t'; break;
            case 'u': {
                unsigned cp = 0;
                if (!read4Hex(c, cp)) {
                    return false;
                }
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    unsigned lo = 0;
                    if (c.i + 2 > c.s.size() || c.s[c.i] != '\\' || c.s[c.i + 1] != 'u') {
                        return false;
                    }
                    c.i += 2;
                    if (!read4Hex(c, lo) || lo < 0xDC00 || lo > 0xDFFF) {
                        return false;
                    }
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    return false;
                }
                appendUtf8(out, cp);
                break;
            }
            default:
                return false;
        }
    }
    return false;
}

bool isDigit(char ch) {
    return ch >= '0' && ch <= '9';
}

// JSON number grammar; the raw token is kept (the API converts it with the core's parseInt).
bool readNumber(Cursor& c, std::string& out) {
    const std::string::size_type start = c.i;
    if (c.i < c.s.size() && c.s[c.i] == '-') ++c.i;
    if (c.i >= c.s.size() || !isDigit(c.s[c.i])) return false;
    if (c.s[c.i] == '0') {
        ++c.i;
    } else {
        while (c.i < c.s.size() && isDigit(c.s[c.i])) ++c.i;
    }
    if (c.i < c.s.size() && c.s[c.i] == '.') {
        ++c.i;
        if (c.i >= c.s.size() || !isDigit(c.s[c.i])) return false;
        while (c.i < c.s.size() && isDigit(c.s[c.i])) ++c.i;
    }
    if (c.i < c.s.size() && (c.s[c.i] == 'e' || c.s[c.i] == 'E')) {
        ++c.i;
        if (c.i < c.s.size() && (c.s[c.i] == '+' || c.s[c.i] == '-')) ++c.i;
        if (c.i >= c.s.size() || !isDigit(c.s[c.i])) return false;
        while (c.i < c.s.size() && isDigit(c.s[c.i])) ++c.i;
    }
    out = c.s.substr(start, c.i - start);
    return true;
}

bool readLiteral(Cursor& c, const char* word) {
    std::string::size_type k = 0;
    while (word[k] != '\0') {
        if (c.i + k >= c.s.size() || c.s[c.i + k] != word[k]) {
            return false;
        }
        ++k;
    }
    c.i += k;
    return true;
}

bool readValue(Cursor& c, JsonField& f) {
    if (c.i >= c.s.size()) return false;
    const char ch = c.s[c.i];
    if (ch == '"') { f.kind = JsonKind::String; return readString(c, f.text); }
    if (ch == 't') { f.kind = JsonKind::Bool; f.flag = true;  return readLiteral(c, "true"); }
    if (ch == 'f') { f.kind = JsonKind::Bool; f.flag = false; return readLiteral(c, "false"); }
    if (ch == 'n') { f.kind = JsonKind::Null; return readLiteral(c, "null"); }
    f.kind = JsonKind::Number;
    return readNumber(c, f.text);   // objects/arrays are rejected here
}

}  // namespace

bool parseFlatObject(const std::string& body, JsonObject& out) {
    out.count = 0;
    Cursor c{body, 0};
    skipWs(c);
    if (c.i == body.size()) {
        return true;
    }
    if (body[c.i] != '{') return false;
    ++c.i;
    skipWs(c);
    if (c.i < body.size() && body[c.i] == '}') {
        ++c.i;
    } else {
        while (true) {
            if (out.count >= JSON_MAX_FIELDS) return false;
            JsonField& f = out.fields[out.count];
            skipWs(c);
            if (c.i >= body.size() || body[c.i] != '"' || !readString(c, f.key)) return false;
            if (findField(out, f.key.c_str()) != nullptr) return false;   // duplicate key
            skipWs(c);
            if (c.i >= body.size() || body[c.i] != ':') return false;
            ++c.i;
            skipWs(c);
            if (!readValue(c, f)) return false;
            ++out.count;
            skipWs(c);
            if (c.i >= body.size()) return false;
            if (body[c.i] == ',') { ++c.i; continue; }
            if (body[c.i] == '}') { ++c.i; break; }
            return false;
        }
    }
    skipWs(c);
    return c.i == body.size();
}

const JsonField* findField(const JsonObject& obj, const char* key) {
    for (int i = 0; i < obj.count; ++i) {
        if (obj.fields[i].key == key) {
            return &obj.fields[i];
        }
    }
    return nullptr;
}
