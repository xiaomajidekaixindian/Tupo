#include "tupo/net/http/HttpRequest.h"
#include <limits>

namespace Tupo {
namespace net {

namespace {
bool equalsIgnoreCase(const std::string &a, const std::string &b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (size_t i = 0; i < a.size(); ++i) {
    char ca = a[i];
    char cb = b[i];
    if (ca >= 'A' && ca <= 'Z') {
      ca = static_cast<char>(ca - 'A' + 'a');
    }
    if (cb >= 'A' && cb <= 'Z') {
      cb = static_cast<char>(cb - 'A' + 'a');
    }
    if (ca != cb) {
      return false;
    }
  }
  return true;
}
} // namespace

HttpRequest::HttpRequest()
    : method_(kInvalid), parseState_(kExpectRequestLine) {}

const char *HttpRequest::methodString() const {
  switch (method_) {
  case kGet:
    return "GET";
  case kPost:
    return "POST";
  case kPut:
    return "PUT";
  case kDelete:
    return "DELETE";
  case kHead:
    return "HEAD";
  default:
    return "UNKNOWN";
  }
}

std::optional<std::string> HttpRequest::getHeader(const std::string &key) const {
  auto it = headers_.find(key);
  if (it != headers_.end()) {
    return it->second;
  }
  // header 名不区分大小写
  for (const auto &pair : headers_) {
    if (equalsIgnoreCase(pair.first, key)) {
      return pair.second;
    }
  }
  return std::nullopt;
}

bool HttpRequest::parseContentLength(size_t &length) const {
  auto value = getHeader("Content-Length");
  if (!value.has_value()) {
    length = 0;
    return true;
  }
  if (value->empty()) {
    return false;
  }
  size_t result = 0;
  for (char c : *value) {
    if (c < '0' || c > '9') {
      return false;
    }
    size_t digit = static_cast<size_t>(c - '0');
    if (result > (std::numeric_limits<size_t>::max() - digit) / 10) {
      return false;
    }
    result = result * 10 + digit;
  }
  length = result;
  return true;
}

size_t HttpRequest::contentLength() const {
  size_t length = 0;
  if (!parseContentLength(length)) {
    return 0;
  }
  return length;
}

std::optional<std::string>
HttpRequest::getPathParam(const std::string &key) const {
  auto it = pathParams_.find(key);
  if (it == pathParams_.end()) {
    return std::nullopt;
  }
  return it->second;
}

std::optional<std::string>
HttpRequest::getQueryParam(const std::string &key) const {
  auto it = queryParams_.find(key);
  if (it == queryParams_.end()) {
    return std::nullopt;
  }
  return it->second;
}
} // namespace net
} // namespace Tupo