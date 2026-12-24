#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <type_traits>
#include <vector>

namespace Tupo {
namespace net {

/**
 * @brief 极简 JSON 值封装
 *
 * 用于 HTTP 请求体解析和响应体序列化，不依赖第三方库。
 */
class Json {
public:
  enum Type {
    kNull,
    kBool,
    kNumber,
    kString,
    kArray,
    kObject
  };

  using Array = std::vector<Json>;
  using Object = std::map<std::string, Json>;

  Json();
  Json(std::nullptr_t) : type_(kNull), bool_(false), number_(0) {}
  Json(bool value) : type_(kBool), bool_(value), number_(0) {}
  Json(const char *value);
  Json(const std::string &value);
  Json(const Array &value);
  Json(const Object &value);
  Json(double value);

  template <typename T,
            typename std::enable_if<std::is_integral<T>::value &&
                                        !std::is_same<T, bool>::value,
                                    int>::type = 0>
  Json(T value) : type_(kNumber), bool_(false), number_(static_cast<double>(value)) {}

  Type type() const { return type_; }
  bool isNull() const { return type_ == kNull; }
  bool isBool() const { return type_ == kBool; }
  bool isNumber() const { return type_ == kNumber; }
  bool isString() const { return type_ == kString; }
  bool isArray() const { return type_ == kArray; }
  bool isObject() const { return type_ == kObject; }

  bool asBool() const { return type_ == kBool ? bool_ : false; }
  double asDouble() const { return type_ == kNumber ? number_ : 0.0; }
  int64_t asInt64() const {
    return type_ == kNumber ? static_cast<int64_t>(number_) : 0;
  }
  int asInt() const { return static_cast<int>(asInt64()); }
  const std::string &asString() const;
  const Array &asArray() const;
  const Object &asObject() const;

  // 对象操作，null 会自动转成对象
  void set(const std::string &key, const Json &value);
  bool contains(const std::string &key) const;
  const Json *find(const std::string &key) const;
  const Json &get(const std::string &key) const;

  // 数组操作，null 会自动转成数组
  void push(const Json &value);

  // 数组或对象的元素个数
  size_t size() const;

  std::string serialize() const;
  static bool parse(const std::string &text, Json *out);

private:
  Type type_;
  bool bool_;
  double number_;
  std::string string_;
  Array array_;
  Object object_;
};

} // namespace net
} // namespace Tupo
