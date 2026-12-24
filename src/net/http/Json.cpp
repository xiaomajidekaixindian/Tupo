#include "tupo/net/http/Json.h"
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <sstream>

namespace Tupo {
namespace net {

namespace {

const int kMaxDepth = 64;

std::string escapeString(const std::string &value) {
  std::string result;
  result.reserve(value.size() + 2);
  result.push_back('"');
  for (unsigned char c : value) {
    switch (c) {
    case '"':
      result += "\\\"";
      break;
    case '\\':
      result += "\\\\";
      break;
    case '\b':
      result += "\\b";
      break;
    case '\f':
      result += "\\f";
      break;
    case '\n':
      result += "\\n";
      break;
    case '\r':
      result += "\\r";
      break;
    case '\t':
      result += "\\t";
      break;
    default:
      if (c < 0x20) {
        char buf[7];
        std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
        result += buf;
      } else {
        result.push_back(static_cast<char>(c));
      }
      break;
    }
  }
  result.push_back('"');
  return result;
}

std::string serializeNumber(double value) {
  if (!std::isfinite(value)) {
    return "null";
  }
  if (value == std::floor(value) &&
      std::fabs(value) <= 9007199254740992.0) {
    return std::to_string(static_cast<long long>(value));
  }
  std::ostringstream oss;
  oss << std::setprecision(15) << value;
  return oss.str();
}

class Parser {
public:
  explicit Parser(const std::string &text) : text_(text), pos_(0) {}

  bool parse(Json &out) {
    skipWhitespace();
    if (!parseValue(out, 0)) {
      return false;
    }
    skipWhitespace();
    return pos_ == text_.size();
  }

private:
  void skipWhitespace() {
    while (pos_ < text_.size()) {
      char c = text_[pos_];
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
        ++pos_;
      } else {
        break;
      }
    }
  }

  bool parseValue(Json &out, int depth) {
    if (depth > kMaxDepth || pos_ >= text_.size()) {
      return false;
    }
    char c = text_[pos_];
    switch (c) {
    case '{':
      return parseObject(out, depth);
    case '[':
      return parseArray(out, depth);
    case '"': {
      std::string value;
      if (!parseString(value)) {
        return false;
      }
      out = Json(value);
      return true;
    }
    case 't':
      return parseLiteral("true", Json(true), out);
    case 'f':
      return parseLiteral("false", Json(false), out);
    case 'n':
      return parseLiteral("null", Json(), out);
    default:
      return parseNumber(out);
    }
  }

  bool parseLiteral(const char *literal, const Json &value, Json &out) {
    size_t len = std::strlen(literal);
    if (text_.compare(pos_, len, literal) != 0) {
      return false;
    }
    pos_ += len;
    out = value;
    return true;
  }

  bool parseNumber(Json &out) {
    size_t start = pos_;
    if (pos_ < text_.size() && text_[pos_] == '-') {
      ++pos_;
    }
    if (pos_ >= text_.size() ||
        !std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
      return false;
    }
    if (text_[pos_] == '0') {
      ++pos_;
    } else {
      while (pos_ < text_.size() &&
             std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
        ++pos_;
      }
    }
    if (pos_ < text_.size() && text_[pos_] == '.') {
      ++pos_;
      if (pos_ >= text_.size() ||
          !std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
        return false;
      }
      while (pos_ < text_.size() &&
             std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
        ++pos_;
      }
    }
    if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
      ++pos_;
      if (pos_ < text_.size() &&
          (text_[pos_] == '+' || text_[pos_] == '-')) {
        ++pos_;
      }
      if (pos_ >= text_.size() ||
          !std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
        return false;
      }
      while (pos_ < text_.size() &&
             std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
        ++pos_;
      }
    }

    std::string numberText = text_.substr(start, pos_ - start);
    char *end = nullptr;
    double value = std::strtod(numberText.c_str(), &end);
    if (end == numberText.c_str() || *end != '\0' || !std::isfinite(value)) {
      return false;
    }
    out = Json(value);
    return true;
  }

  bool parseHex4(uint32_t &value) {
    if (pos_ + 4 > text_.size()) {
      return false;
    }
    value = 0;
    for (int i = 0; i < 4; ++i) {
      char c = text_[pos_++];
      value <<= 4;
      if (c >= '0' && c <= '9') {
        value |= static_cast<uint32_t>(c - '0');
      } else if (c >= 'a' && c <= 'f') {
        value |= static_cast<uint32_t>(c - 'a' + 10);
      } else if (c >= 'A' && c <= 'F') {
        value |= static_cast<uint32_t>(c - 'A' + 10);
      } else {
        return false;
      }
    }
    return true;
  }

  static void appendUtf8(uint32_t codePoint, std::string &out) {
    if (codePoint <= 0x7F) {
      out.push_back(static_cast<char>(codePoint));
    } else if (codePoint <= 0x7FF) {
      out.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
      out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    } else if (codePoint <= 0xFFFF) {
      out.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
      out.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    } else {
      out.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
      out.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    }
  }

  bool parseString(std::string &out) {
    if (pos_ >= text_.size() || text_[pos_] != '"') {
      return false;
    }
    ++pos_;
    out.clear();
    while (pos_ < text_.size()) {
      unsigned char c = static_cast<unsigned char>(text_[pos_++]);
      if (c == '"') {
        return true;
      }
      if (c == '\\') {
        if (pos_ >= text_.size()) {
          return false;
        }
        char esc = text_[pos_++];
        switch (esc) {
        case '"':
          out.push_back('"');
          break;
        case '\\':
          out.push_back('\\');
          break;
        case '/':
          out.push_back('/');
          break;
        case 'b':
          out.push_back('\b');
          break;
        case 'f':
          out.push_back('\f');
          break;
        case 'n':
          out.push_back('\n');
          break;
        case 'r':
          out.push_back('\r');
          break;
        case 't':
          out.push_back('\t');
          break;
        case 'u': {
          uint32_t codePoint = 0;
          if (!parseHex4(codePoint)) {
            return false;
          }
          if (codePoint >= 0xD800 && codePoint <= 0xDBFF) {
            if (pos_ + 1 >= text_.size() || text_[pos_] != '\\' ||
                text_[pos_ + 1] != 'u') {
              return false;
            }
            pos_ += 2;
            uint32_t low = 0;
            if (!parseHex4(low) || low < 0xDC00 || low > 0xDFFF) {
              return false;
            }
            codePoint = 0x10000 + ((codePoint - 0xD800) << 10) +
                        (low - 0xDC00);
          } else if (codePoint >= 0xDC00 && codePoint <= 0xDFFF) {
            return false;
          }
          appendUtf8(codePoint, out);
          break;
        }
        default:
          return false;
        }
      } else if (c < 0x20) {
        return false;
      } else {
        out.push_back(static_cast<char>(c));
      }
    }
    return false;
  }

  bool parseArray(Json &out, int depth) {
    ++pos_;
    Json result = Json(Json::Array());
    skipWhitespace();
    if (pos_ < text_.size() && text_[pos_] == ']') {
      ++pos_;
      out = result;
      return true;
    }
    while (true) {
      skipWhitespace();
      Json value;
      if (!parseValue(value, depth + 1)) {
        return false;
      }
      result.push(value);
      skipWhitespace();
      if (pos_ >= text_.size()) {
        return false;
      }
      if (text_[pos_] == ',') {
        ++pos_;
        continue;
      }
      if (text_[pos_] == ']') {
        ++pos_;
        out = result;
        return true;
      }
      return false;
    }
  }

  bool parseObject(Json &out, int depth) {
    ++pos_;
    Json result = Json(Json::Object());
    skipWhitespace();
    if (pos_ < text_.size() && text_[pos_] == '}') {
      ++pos_;
      out = result;
      return true;
    }
    while (true) {
      skipWhitespace();
      if (pos_ >= text_.size() || text_[pos_] != '"') {
        return false;
      }
      std::string key;
      if (!parseString(key)) {
        return false;
      }
      skipWhitespace();
      if (pos_ >= text_.size() || text_[pos_] != ':') {
        return false;
      }
      ++pos_;
      skipWhitespace();
      Json value;
      if (!parseValue(value, depth + 1)) {
        return false;
      }
      result.set(key, value);
      skipWhitespace();
      if (pos_ >= text_.size()) {
        return false;
      }
      if (text_[pos_] == ',') {
        ++pos_;
        continue;
      }
      if (text_[pos_] == '}') {
        ++pos_;
        out = result;
        return true;
      }
      return false;
    }
  }

  const std::string &text_;
  size_t pos_;
};

} // namespace

Json::Json() : type_(kNull), bool_(false), number_(0) {}

Json::Json(const char *value)
    : type_(kString), bool_(false), number_(0),
      string_(value == nullptr ? "" : value) {}

Json::Json(const std::string &value)
    : type_(kString), bool_(false), number_(0), string_(value) {}

Json::Json(const Array &value)
    : type_(kArray), bool_(false), number_(0), array_(value) {}

Json::Json(const Object &value)
    : type_(kObject), bool_(false), number_(0), object_(value) {}

Json::Json(double value)
    : type_(kNumber), bool_(false), number_(value) {}

const std::string &Json::asString() const {
  static const std::string empty;
  return type_ == kString ? string_ : empty;
}

const Json::Array &Json::asArray() const {
  static const Array empty;
  return type_ == kArray ? array_ : empty;
}

const Json::Object &Json::asObject() const {
  static const Object empty;
  return type_ == kObject ? object_ : empty;
}

void Json::set(const std::string &key, const Json &value) {
  if (type_ == kNull) {
    type_ = kObject;
  }
  if (type_ != kObject) {
    return;
  }
  object_[key] = value;
}

bool Json::contains(const std::string &key) const {
  return find(key) != nullptr;
}

const Json *Json::find(const std::string &key) const {
  if (type_ != kObject) {
    return nullptr;
  }
  auto it = object_.find(key);
  if (it == object_.end()) {
    return nullptr;
  }
  return &it->second;
}

const Json &Json::get(const std::string &key) const {
  static const Json nullValue;
  const Json *value = find(key);
  return value == nullptr ? nullValue : *value;
}

void Json::push(const Json &value) {
  if (type_ == kNull) {
    type_ = kArray;
  }
  if (type_ != kArray) {
    return;
  }
  array_.push_back(value);
}

size_t Json::size() const {
  if (type_ == kArray) {
    return array_.size();
  }
  if (type_ == kObject) {
    return object_.size();
  }
  return 0;
}

std::string Json::serialize() const {
  switch (type_) {
  case kNull:
    return "null";
  case kBool:
    return bool_ ? "true" : "false";
  case kNumber:
    return serializeNumber(number_);
  case kString:
    return escapeString(string_);
  case kArray: {
    std::string result = "[";
    for (size_t i = 0; i < array_.size(); ++i) {
      if (i > 0) {
        result += ',';
      }
      result += array_[i].serialize();
    }
    result += ']';
    return result;
  }
  case kObject: {
    std::string result = "{";
    bool first = true;
    for (const auto &pair : object_) {
      if (!first) {
        result += ',';
      }
      first = false;
      result += escapeString(pair.first);
      result += ':';
      result += pair.second.serialize();
    }
    result += '}';
    return result;
  }
  }
  return "null";
}

bool Json::parse(const std::string &text, Json *out) {
  if (out == nullptr) {
    return false;
  }
  Parser parser(text);
  Json result;
  if (!parser.parse(result)) {
    return false;
  }
  *out = result;
  return true;
}

} // namespace net
} // namespace Tupo
