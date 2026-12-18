// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace vier {

// Minimal ordered JSON value. Object key order is preserved so project
// files stay diff-friendly. Numbers are stored as double plus an integer
// fast-path flag for exact ids/counts within 2^53.
class Json {
public:
    enum class Type { Null, Bool, Int, Double, String, Array, Object };
    using Array = std::vector<Json>;
    using Object = std::vector<std::pair<std::string, Json>>;

    Json() : value_(std::monostate{}) {}
    Json(std::nullptr_t) : value_(std::monostate{}) {}
    Json(bool v) : value_(v) {}
    Json(int v) : value_(static_cast<std::int64_t>(v)) {}
    Json(std::int64_t v) : value_(v) {}
    Json(double v) : value_(v) {}
    Json(const char* v) : value_(std::string(v)) {}
    Json(std::string v) : value_(std::move(v)) {}
    Json(Array v) : value_(std::move(v)) {}
    Json(Object v) : value_(std::move(v)) {}

    static Json array() { return Json(Array{}); }
    static Json object() { return Json(Object{}); }

    Type type() const {
        if (std::holds_alternative<std::monostate>(value_)) return Type::Null;
        if (std::holds_alternative<bool>(value_)) return Type::Bool;
        if (std::holds_alternative<std::int64_t>(value_)) return Type::Int;
        if (std::holds_alternative<double>(value_)) return Type::Double;
        if (std::holds_alternative<std::string>(value_)) return Type::String;
        if (std::holds_alternative<Array>(value_)) return Type::Array;
        return Type::Object;
    }
    bool isNull() const { return type() == Type::Null; }
    bool isObject() const { return type() == Type::Object; }
    bool isArray() const { return type() == Type::Array; }
    bool isString() const { return type() == Type::String; }
    bool isNumber() const { return type() == Type::Int || type() == Type::Double; }

    bool asBool(bool fallback = false) const {
        if (auto* p = std::get_if<bool>(&value_)) return *p;
        return fallback;
    }
    std::int64_t asInt(std::int64_t fallback = 0) const {
        if (auto* p = std::get_if<std::int64_t>(&value_)) return *p;
        if (auto* p = std::get_if<double>(&value_)) return static_cast<std::int64_t>(*p);
        return fallback;
    }
    double asDouble(double fallback = 0.0) const {
        if (auto* p = std::get_if<double>(&value_)) return *p;
        if (auto* p = std::get_if<std::int64_t>(&value_)) return static_cast<double>(*p);
        return fallback;
    }
    const std::string& asString() const {
        static const std::string empty;
        if (auto* p = std::get_if<std::string>(&value_)) return *p;
        return empty;
    }
    const Array& asArray() const {
        static const Array empty;
        if (auto* p = std::get_if<Array>(&value_)) return *p;
        return empty;
    }
    Array& asArrayMut() { return std::get<Array>(value_); }
    const Object& asObject() const {
        static const Object empty;
        if (auto* p = std::get_if<Object>(&value_)) return *p;
        return empty;
    }
    Object& asObjectMut() { return std::get<Object>(value_); }

    const Json* find(const std::string& key) const {
        if (!isObject()) return nullptr;
        for (const auto& kv : asObject())
            if (kv.first == key) return &kv.second;
        return nullptr;
    }
    Json* find(const std::string& key) {
        if (!isObject()) return nullptr;
        for (auto& kv : asObjectMut())
            if (kv.first == key) return &kv.second;
        return nullptr;
    }
    // Sets (replacing) a key; object must be an object.
    void set(const std::string& key, Json v) {
        if (!isObject()) *this = Json(Object{});
        if (Json* p = find(key)) { *p = std::move(v); return; }
        asObjectMut().emplace_back(key, std::move(v));
    }
    void push(Json v) {
        if (!isArray()) *this = Json(Array{});
        asArrayMut().push_back(std::move(v));
    }

private:
    std::variant<std::monostate, bool, std::int64_t, double, std::string, Array, Object> value_;
};

std::optional<Json> parseJson(const std::string& text, std::string* error = nullptr);
std::string stringifyJson(const Json& v, int indent = 2);

} // namespace vier
