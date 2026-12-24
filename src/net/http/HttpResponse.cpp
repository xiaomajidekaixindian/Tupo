#include "tupo/net/http/HttpResponse.h"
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

HttpResponse::HttpResponse() : statusCode_(k200Ok) {}

std::optional<std::string>
HttpResponse::getHeader(const std::string &key) const {
  auto it = headers_.find(key);
  if (it != headers_.end()) {
    return it->second;
  }
  for (const auto &pair : headers_) {
    if (equalsIgnoreCase(pair.first, key)) {
      return pair.second;
    }
  }
  return std::nullopt;
}

std::string HttpResponse::serialize() const {
  std::ostringstream oss;

  // 状态行
  oss << "HTTP/1.1 " << statusCode_ << " ";
  if (!statusMessage_.empty()) {
    oss << statusMessage_;
  } else {
    switch (statusCode_) {
    case k200Ok:
      oss << "OK";
      break;
    case k301MovedPermanently:
      oss << "Moved Permanently";
      break;
    case k400BadRequest:
      oss << "Bad Request";
      break;
    case k404NotFound:
      oss << "Not Found";
      break;
    case k405MethodNotAllowed:
      oss << "Method Not Allowed";
      break;
    case k500InternalServerError:
      oss << "Internal Server Error";
      break;
    default:
      oss << "Unknown";
      break;
    }
  }
  oss << "\r\n";

  // 响应头
  // 没有设置就自动添加，空消息体也要输出 0
  if (!getHeader("Content-Length").has_value()) {
    oss << "Content-Length: " << body_.size() << "\r\n";
  }
  // 没有设置 Connection，默认 keep-alive
  if (!getHeader("Connection").has_value()) {
    oss << "Connection: keep-alive\r\n";
  }
  for (const auto &pair : headers_) {
    oss << pair.first << ": " << pair.second << "\r\n";
  }

  oss << "\r\n";

  // 3. 消息体
  oss << body_;

  return oss.str();
}
} // namespace net
} // namespace Tupo