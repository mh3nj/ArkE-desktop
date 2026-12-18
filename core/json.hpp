#pragma once

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace arke {

struct JsonValue;
using JsonArray = std::vector<JsonValue>;
using JsonObject = std::map<std::string, JsonValue>;

struct JsonValue {
  using Storage = std::variant<std::nullptr_t, bool, double, std::string, JsonArray, JsonObject>;
  Storage data = nullptr;

  JsonValue() = default;
  JsonValue(std::nullptr_t) : data(nullptr) {}
  JsonValue(bool b) : data(b) {}
  JsonValue(int i) : data(static_cast<double>(i)) {}
  JsonValue(double d) : data(d) {}
  JsonValue(const char* s) : data(std::string(s ? s : "")) {}
  JsonValue(std::string s) : data(std::move(s)) {}
  JsonValue(JsonArray a) : data(std::move(a)) {}
  JsonValue(JsonObject o) : data(std::move(o)) {}

  bool isNull() const { return std::holds_alternative<std::nullptr_t>(data); }
  bool isBool() const { return std::holds_alternative<bool>(data); }
  bool isNumber() const { return std::holds_alternative<double>(data); }
  bool isString() const { return std::holds_alternative<std::string>(data); }
  bool isArray() const { return std::holds_alternative<JsonArray>(data); }
  bool isObject() const { return std::holds_alternative<JsonObject>(data); }

  const JsonArray& asArray() const {
    static const JsonArray empty;
    return isArray() ? std::get<JsonArray>(data) : empty;
  }

  const JsonObject& asObject() const {
    static const JsonObject empty;
    return isObject() ? std::get<JsonObject>(data) : empty;
  }

  std::string asString(const std::string& def = "") const {
    return isString() ? std::get<std::string>(data) : def;
  }

  bool asBool(bool def = false) const {
    return isBool() ? std::get<bool>(data) : def;
  }

  double asDouble(double def = 0.0) const {
    return isNumber() ? std::get<double>(data) : def;
  }

  int asInt(int def = 0) const {
    return isNumber() ? static_cast<int>(std::get<double>(data)) : def;
  }

  const JsonValue* get(const std::string& key) const {
    if (!isObject()) return nullptr;
    const auto& obj = std::get<JsonObject>(data);
    auto it = obj.find(key);
    return it == obj.end() ? nullptr : &it->second;
  }

  std::string getString(const std::string& key, const std::string& def = "") const {
    const auto* v = get(key);
    return (v && v->isString()) ? v->asString() : def;
  }

  bool getBool(const std::string& key, bool def = false) const {
    const auto* v = get(key);
    return (v && v->isBool()) ? v->asBool() : def;
  }

  double getDouble(const std::string& key, double def = 0.0) const {
    const auto* v = get(key);
    return (v && v->isNumber()) ? v->asDouble() : def;
  }

  int getInt(const std::string& key, int def = 0) const {
    const auto* v = get(key);
    return (v && v->isNumber()) ? v->asInt() : def;
  }

  static std::string escapeString(const std::string& s) {
    std::string out = "\"";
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
            snprintf(buf, sizeof(buf), "\\u%04x", c);
            out += buf;
          } else {
            out.push_back(static_cast<char>(c));
          }
      }
    }
    out.push_back('"');
    return out;
  }

  std::string dump(int indent = 0, int depth = 0) const {
    if (isNull()) return "null";
    if (isBool()) return asBool() ? "true" : "false";
    if (isNumber()) {
      double d = asDouble();
      if (d == static_cast<long long>(d)) return std::to_string(static_cast<long long>(d));
      std::ostringstream oss;
      oss << d;
      return oss.str();
    }
    if (isString()) return escapeString(asString());
    std::string nl = indent > 0 ? "\n" : "";
    std::string pad(static_cast<size_t>((depth + 1) * indent), ' ');
    std::string closePad(static_cast<size_t>(depth * indent), ' ');
    if (isArray()) {
      const auto& a = asArray();
      if (a.empty()) return "[]";
      std::string out = "[" + nl;
      for (size_t i = 0; i < a.size(); ++i) {
        if (indent > 0) out += pad;
        out += a[i].dump(indent, depth + 1);
        if (i + 1 < a.size()) out += ",";
        out += nl;
      }
      if (indent > 0) out += closePad;
      return out + "]";
    }
    const auto& o = asObject();
    if (o.empty()) return "{}";
    std::string out = "{" + nl;
    size_t idx = 0;
    for (const auto& [k, v] : o) {
      if (indent > 0) out += pad;
      out += escapeString(k) + (indent > 0 ? ": " : ":") + v.dump(indent, depth + 1);
      if (++idx < o.size()) out += ",";
      out += nl;
    }
    if (indent > 0) out += closePad;
    return out + "}";
  }
};

class JsonParser {
public:
  static JsonValue parse(const std::string& input) {
    JsonParser p(input);
    p.skipWs();
    JsonValue val = p.parseValue();
    p.skipWs();
    return val;
  }

private:
  const std::string& src_;
  size_t pos_ = 0;

  explicit JsonParser(const std::string& s) : src_(s) {}

  void skipWs() {
    while (pos_ < src_.size() && (src_[pos_] == ' ' || src_[pos_] == '\t' || src_[pos_] == '\n' || src_[pos_] == '\r')) {
      ++pos_;
    }
  }

  char peek() const { return pos_ < src_.size() ? src_[pos_] : '\0'; }
  char get() { return pos_ < src_.size() ? src_[pos_++] : '\0'; }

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

  uint32_t parseHex4() {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) {
      char c = get();
      v <<= 4;
      if (c >= '0' && c <= '9') v |= static_cast<uint32_t>(c - '0');
      else if (c >= 'a' && c <= 'f') v |= static_cast<uint32_t>(10 + c - 'a');
      else if (c >= 'A' && c <= 'F') v |= static_cast<uint32_t>(10 + c - 'A');
      else throw std::runtime_error("Invalid unicode escape");
    }
    return v;
  }

  std::string parseString() {
    if (get() != '"') throw std::runtime_error("Expected '\"'");
    std::string out;
    while (pos_ < src_.size()) {
      char c = get();
      if (c == '"') return out;
      if (c == '\\') {
        char e = get();
        switch (e) {
          case '"': out.push_back('"'); break;
          case '\\': out.push_back('\\'); break;
          case '/': out.push_back('/'); break;
          case 'b': out.push_back('\b'); break;
          case 'f': out.push_back('\f'); break;
          case 'n': out.push_back('\n'); break;
          case 'r': out.push_back('\r'); break;
          case 't': out.push_back('\t'); break;
          case 'u': {
            uint32_t cp = parseHex4();
            if (cp >= 0xD800 && cp <= 0xDBFF && pos_ + 1 < src_.size() && src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
              pos_ += 2;
              uint32_t lo = parseHex4();
              cp = 0x10000 + (((cp - 0xD800) << 10) | (lo - 0xDC00));
            }
            appendUtf8(out, cp);
            break;
          }
          default: out.push_back(e); break;
        }
      } else {
        out.push_back(c);
      }
    }
    throw std::runtime_error("Unterminated string");
  }

  JsonValue parseNumber() {
    size_t start = pos_;
    if (peek() == '-') ++pos_;
    while (pos_ < src_.size() && (std::isdigit(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '.' ||
                                  src_[pos_] == 'e' || src_[pos_] == 'E' || src_[pos_] == '+' || src_[pos_] == '-')) {
      ++pos_;
    }
    return JsonValue(std::strtod(src_.substr(start, pos_ - start).c_str(), nullptr));
  }

  JsonValue parseValue() {
    skipWs();
    char c = peek();
    if (c == '"') return JsonValue(parseString());
    if (c == '{') {
      get();
      JsonObject obj;
      skipWs();
      if (peek() == '}') {
        get();
        return JsonValue(std::move(obj));
      }
      while (pos_ < src_.size()) {
        skipWs();
        std::string key = parseString();
        skipWs();
        if (get() != ':') throw std::runtime_error("Expected ':'");
        obj[std::move(key)] = parseValue();
        skipWs();
        char sep = get();
        if (sep == '}') break;
        if (sep != ',') throw std::runtime_error("Expected ',' or '}'");
      }
      return JsonValue(std::move(obj));
    }
    if (c == '[') {
      get();
      JsonArray arr;
      skipWs();
      if (peek() == ']') {
        get();
        return JsonValue(std::move(arr));
      }
      while (pos_ < src_.size()) {
        arr.push_back(parseValue());
        skipWs();
        char sep = get();
        if (sep == ']') break;
        if (sep != ',') throw std::runtime_error("Expected ',' or ']'");
      }
      return JsonValue(std::move(arr));
    }
    if (c == 't' && src_.compare(pos_, 4, "true") == 0) {
      pos_ += 4;
      return JsonValue(true);
    }
    if (c == 'f' && src_.compare(pos_, 5, "false") == 0) {
      pos_ += 5;
      return JsonValue(false);
    }
    if (c == 'n' && src_.compare(pos_, 4, "null") == 0) {
      pos_ += 4;
      return JsonValue(nullptr);
    }
    if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
      return parseNumber();
    }
    throw std::runtime_error("Unexpected JSON token");
  }
};

} // namespace arke
