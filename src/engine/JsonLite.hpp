#pragma once
#include <cctype>
#include <cstdint>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace miami::json {

struct Value;
using Array = std::vector<Value>;
using Object = std::map<std::string, Value>;

struct Value {
    using Variant = std::variant<std::nullptr_t, bool, double, std::string, Array, Object>;
    Variant data{nullptr};

    Value() = default;
    Value(std::nullptr_t) : data(nullptr) {}
    Value(bool b) : data(b) {}
    Value(int i) : data(static_cast<double>(i)) {}
    Value(double d) : data(d) {}
    Value(const char* s) : data(std::string(s)) {}
    Value(std::string s) : data(std::move(s)) {}
    Value(Array a) : data(std::move(a)) {}
    Value(Object o) : data(std::move(o)) {}

    bool isNull() const { return std::holds_alternative<std::nullptr_t>(data); }
    bool isBool() const { return std::holds_alternative<bool>(data); }
    bool isNumber() const { return std::holds_alternative<double>(data); }
    bool isString() const { return std::holds_alternative<std::string>(data); }
    bool isArray() const { return std::holds_alternative<Array>(data); }
    bool isObject() const { return std::holds_alternative<Object>(data); }

    bool asBool(bool def = false) const { return isBool() ? std::get<bool>(data) : def; }
    int asInt(int def = 0) const { return isNumber() ? static_cast<int>(std::get<double>(data)) : def; }
    double asDouble(double def = 0.0) const { return isNumber() ? std::get<double>(data) : def; }
    const std::string& asString() const {
        static const std::string empty;
        return isString() ? std::get<std::string>(data) : empty;
    }
    const Array& asArray() const {
        static const Array empty;
        return isArray() ? std::get<Array>(data) : empty;
    }
    const Object& asObject() const {
        static const Object empty;
        return isObject() ? std::get<Object>(data) : empty;
    }

    const Value& get(const std::string& key) const {
        static const Value nullVal;
        if (!isObject()) return nullVal;
        const auto& obj = std::get<Object>(data);
        auto it = obj.find(key);
        return (it != obj.end()) ? it->second : nullVal;
    }
};

namespace detail {
class Parser {
public:
    explicit Parser(const std::string& src) : s_(src), pos_(0) {}

    Value parse() {
        skipWs();
        Value v = parseValue();
        skipWs();
        return v;
    }

private:
    const std::string& s_;
    size_t pos_;

    void skipWs() {
        while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_]))) {
            ++pos_;
        }
    }

    char peek() const { return pos_ < s_.size() ? s_[pos_] : '\0'; }
    char next() { return pos_ < s_.size() ? s_[pos_++] : '\0'; }

    Value parseValue() {
        skipWs();
        char c = peek();
        if (c == '"') return Value(parseString());
        if (c == '{') return Value(parseObject());
        if (c == '[') return Value(parseArray());
        if (c == 't') { expect("true"); return Value(true); }
        if (c == 'f') { expect("false"); return Value(false); }
        if (c == 'n') { expect("null"); return Value(nullptr); }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parseNumber();
        throw std::runtime_error("Unexpected character in JSON at pos " + std::to_string(pos_));
    }

    void expect(const char* lit) {
        while (*lit) {
            if (next() != *lit++) throw std::runtime_error("Invalid JSON literal");
        }
    }

    static void appendUtf8(std::string& out, uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    std::string parseString() {
        if (next() != '"') throw std::runtime_error("Expected '\"'");
        std::string out;
        while (pos_ < s_.size()) {
            char c = next();
            if (c == '"') return out;
            if (c == '\\') {
                char esc = next();
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        if (pos_ + 4 > s_.size()) throw std::runtime_error("Bad \\u escape");
                        uint32_t cp = std::stoul(s_.substr(pos_, 4), nullptr, 16);
                        pos_ += 4;
                        appendUtf8(out, cp);
                        break;
                    }
                    default: out.push_back(esc); break;
                }
            } else {
                out.push_back(c);
            }
        }
        throw std::runtime_error("Unterminated JSON string");
    }

    Value parseNumber() {
        size_t start = pos_;
        if (peek() == '-') ++pos_;
        while (std::isdigit(static_cast<unsigned char>(peek()))) ++pos_;
        if (peek() == '.') {
            ++pos_;
            while (std::isdigit(static_cast<unsigned char>(peek()))) ++pos_;
        }
        if (peek() == 'e' || peek() == 'E') {
            ++pos_;
            if (peek() == '+' || peek() == '-') ++pos_;
            while (std::isdigit(static_cast<unsigned char>(peek()))) ++pos_;
        }
        return Value(std::stod(s_.substr(start, pos_ - start)));
    }

    Array parseArray() {
        next(); // '['
        Array arr;
        skipWs();
        if (peek() == ']') { next(); return arr; }
        while (true) {
            arr.push_back(parseValue());
            skipWs();
            char c = next();
            if (c == ']') break;
            if (c != ',') throw std::runtime_error("Expected ',' or ']' in array");
        }
        return arr;
    }

    Object parseObject() {
        next(); // '{'
        Object obj;
        skipWs();
        if (peek() == '}') { next(); return obj; }
        while (true) {
            skipWs();
            std::string k = parseString();
            skipWs();
            if (next() != ':') throw std::runtime_error("Expected ':' in object");
            obj.emplace(std::move(k), parseValue());
            skipWs();
            char c = next();
            if (c == '}') break;
            if (c != ',') throw std::runtime_error("Expected ',' or '}' in object");
        }
        return obj;
    }
};

inline void writeEscaped(std::ostringstream& os, const std::string& str) {
    os << '"';
    for (unsigned char c : str) {
        switch (c) {
            case '"': os << "\\\""; break;
            case '\\': os << "\\\\"; break;
            case '\b': os << "\\b"; break;
            case '\f': os << "\\f"; break;
            case '\n': os << "\\n"; break;
            case '\r': os << "\\r"; break;
            case '\t': os << "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    os << buf;
                } else {
                    os << static_cast<char>(c);
                }
                break;
        }
    }
    os << '"';
}

inline void dumpImpl(std::ostringstream& os, const Value& v, int indent, int depth) {
    auto pad = [&](int d) {
        if (indent > 0) os << std::string(static_cast<size_t>(d * indent), ' ');
    };
    if (v.isNull()) { os << "null"; }
    else if (v.isBool()) { os << (v.asBool() ? "true" : "false"); }
    else if (v.isNumber()) { os << v.asDouble(); }
    else if (v.isString()) { writeEscaped(os, v.asString()); }
    else if (v.isArray()) {
        const auto& a = v.asArray();
        if (a.empty()) { os << "[]"; return; }
        os << '[';
        if (indent > 0) os << '\n';
        for (size_t i = 0; i < a.size(); ++i) {
            pad(depth + 1);
            dumpImpl(os, a[i], indent, depth + 1);
            if (i + 1 < a.size()) os << ',';
            if (indent > 0) os << '\n';
        }
        pad(depth);
        os << ']';
    } else if (v.isObject()) {
        const auto& o = v.asObject();
        if (o.empty()) { os << "{}"; return; }
        os << '{';
        if (indent > 0) os << '\n';
        size_t i = 0;
        for (const auto& [k, val] : o) {
            pad(depth + 1);
            writeEscaped(os, k);
            os << (indent > 0 ? ": " : ":");
            dumpImpl(os, val, indent, depth + 1);
            if (++i < o.size()) os << ',';
            if (indent > 0) os << '\n';
        }
        pad(depth);
        os << '}';
    }
}
} // namespace detail

inline Value parse(const std::string& src) {
    return detail::Parser(src).parse();
}

inline std::string dump(const Value& v, int indent = 2) {
    std::ostringstream os;
    detail::dumpImpl(os, v, indent, 0);
    return os.str();
}

} // namespace miami::json
