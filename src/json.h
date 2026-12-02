#pragma once
// 轻量 JSON (仅本项目需要的能力: 解析/生成/取值)
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <sstream>
#include <cmath>

namespace json {

enum class Type { Null, Bool, Number, String, Array, Object };

class Value {
public:
    Type type = Type::Null;
    bool b = false;
    double num = 0;
    std::string str;
    std::vector<Value> arr;
    std::vector<std::pair<std::string, Value>> obj;

    Value() = default;
    static Value Null() { return Value(); }
    static Value Bool(bool v) { Value x; x.type = Type::Bool; x.b = v; return x; }
    static Value Num(double v) { Value x; x.type = Type::Number; x.num = v; return x; }
    static Value Str(const std::string& v) { Value x; x.type = Type::String; x.str = v; return x; }
    static Value Arr() { Value x; x.type = Type::Array; return x; }
    static Value Obj() { Value x; x.type = Type::Object; return x; }

    bool isObj() const { return type == Type::Object; }
    bool isArr() const { return type == Type::Array; }
    bool isStr() const { return type == Type::String; }

    void set(const std::string& k, Value v) {
        if (type != Type::Object) { type = Type::Object; }
        for (auto& kv : obj) if (kv.first == k) { kv.second = std::move(v); return; }
        obj.emplace_back(k, std::move(v));
    }
    void set(const std::string& k, const std::string& v) { set(k, Str(v)); }
    void set(const std::string& k, const char* v) { set(k, Str(v ? v : "")); }
    void set(const std::string& k, double v) { set(k, Num(v)); }
    void set(const std::string& k, int v) { set(k, Num((double)v)); }
    void set(const std::string& k, bool v) { set(k, Bool(v)); }
    void push(Value v) { if (type != Type::Array) type = Type::Array; arr.push_back(std::move(v)); }

    const Value* get(const std::string& k) const {
        if (type != Type::Object) return nullptr;
        for (auto& kv : obj) if (kv.first == k) return &kv.second;
        return nullptr;
    }
    std::string getStr(const std::string& k, const std::string& def = "") const {
        auto v = get(k); return (v && v->type == Type::String) ? v->str : def;
    }
    double getNum(const std::string& k, double def = 0) const {
        auto v = get(k); return (v && v->type == Type::Number) ? v->num : def;
    }
    bool getBool(const std::string& k, bool def = false) const {
        auto v = get(k); return (v && v->type == Type::Bool) ? v->b : def;
    }
};

// ---- 解析 ----
class Parser {
public:
    explicit Parser(const std::string& s) : src(s), i(0) {}
    Value parse() { skipWs(); Value v = parseValue(); return v; }
    bool ok = true;
private:
    const std::string& src; size_t i;
    void skipWs() { while (i < src.size() && (src[i]==' '||src[i]=='\t'||src[i]=='\n'||src[i]=='\r')) ++i; }
    char peek() { return i < src.size() ? src[i] : '\0'; }
    Value parseValue() {
        skipWs();
        char c = peek();
        if (c == '{') return parseObj();
        if (c == '[') return parseArr();
        if (c == '"') return Value::Str(parseStr());
        if (c == 't') { i += 4; return Value::Bool(true); }
        if (c == 'f') { i += 5; return Value::Bool(false); }
        if (c == 'n') { i += 4; return Value::Null(); }
        return parseNum();
    }
    Value parseObj() {
        Value v = Value::Obj(); ++i; skipWs();
        if (peek() == '}') { ++i; return v; }
        while (i < src.size()) {
            skipWs();
            std::string k = parseStr();
            skipWs(); if (peek() == ':') ++i;
            Value val = parseValue();
            v.obj.emplace_back(k, std::move(val));
            skipWs();
            if (peek() == ',') { ++i; continue; }
            if (peek() == '}') { ++i; break; }
            break;
        }
        return v;
    }
    Value parseArr() {
        Value v = Value::Arr(); ++i; skipWs();
        if (peek() == ']') { ++i; return v; }
        while (i < src.size()) {
            v.arr.push_back(parseValue());
            skipWs();
            if (peek() == ',') { ++i; continue; }
            if (peek() == ']') { ++i; break; }
            break;
        }
        return v;
    }
    std::string parseStr() {
        std::string out;
        if (peek() != '"') { ok = false; return out; }
        ++i;
        while (i < src.size() && src[i] != '"') {
            char c = src[i++];
            if (c == '\\' && i < src.size()) {
                char e = src[i++];
                switch (e) {
                    case 'n': out += '\n'; break;
                    case 't': out += '\t'; break;
                    case 'r': out += '\r'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'u': {
                        if (i + 4 <= src.size()) {
                            unsigned cp = std::stoul(src.substr(i, 4), nullptr, 16); i += 4;
                            if (cp < 0x80) out += (char)cp;
                            else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
                            else { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
                        }
                        break;
                    }
                    default: out += e;
                }
            } else out += c;
        }
        if (i < src.size()) ++i;
        return out;
    }
    Value parseNum() {
        size_t st = i;
        while (i < src.size() && (std::isdigit((unsigned char)src[i]) || src[i]=='-'||src[i]=='+'||src[i]=='.'||src[i]=='e'||src[i]=='E')) ++i;
        if (st == i) { ok = false; return Value(); }
        try { return Value::Num(std::stod(src.substr(st, i - st))); } catch (...) { return Value::Num(0); }
    }
};

inline Value Parse(const std::string& s) { Parser p(s); return p.parse(); }

// ---- 序列化 ----
inline void escTo(std::string& o, const std::string& s) {
    o += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default:
                if (c < 0x20) { char buf[8]; snprintf(buf, sizeof(buf), "\\u%04x", c); o += buf; }
                else o += (char)c;
        }
    }
    o += '"';
}

inline void dumpTo(std::string& o, const Value& v, bool pretty, int indent) {
    auto pad = [&](int n) { if (pretty) { o += '\n'; o.append(n * 2, ' '); } };
    switch (v.type) {
        case Type::Null: o += "null"; break;
        case Type::Bool: o += v.b ? "true" : "false"; break;
        case Type::Number: {
            double d = v.num;
            if (std::isfinite(d) && d == std::floor(d) && std::fabs(d) < 1e15) {
                char buf[32]; snprintf(buf, sizeof(buf), "%.0f", d); o += buf;
            } else {
                std::ostringstream ss; ss.precision(15); ss << d; o += ss.str();
            }
            break;
        }
        case Type::String: escTo(o, v.str); break;
        case Type::Array: {
            o += '[';
            for (size_t k = 0; k < v.arr.size(); ++k) {
                if (k) o += ',';
                if (pretty) pad(indent + 1);
                dumpTo(o, v.arr[k], pretty, indent + 1);
            }
            if (pretty && !v.arr.empty()) pad(indent);
            o += ']';
            break;
        }
        case Type::Object: {
            o += '{';
            for (size_t k = 0; k < v.obj.size(); ++k) {
                if (k) o += ',';
                if (pretty) pad(indent + 1);
                escTo(o, v.obj[k].first);
                o += ':';
                if (pretty) o += ' ';
                dumpTo(o, v.obj[k].second, pretty, indent + 1);
            }
            if (pretty && !v.obj.empty()) pad(indent);
            o += '}';
            break;
        }
    }
}

inline std::string Dump(const Value& v, bool pretty = false) {
    std::string o; dumpTo(o, v, pretty, 0); return o;
}

} // namespace json
