#pragma once
#include "tupo/net/http/HttpRequest.h"
#include "tupo/net/http/HttpResponse.h"
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Tupo {
namespace net {

class HttpRouter {
public:
  using Handler = std::function<void(const HttpRequest &, HttpResponse &)>;

  HttpRouter();

  void get(const std::string &pattern, Handler handler);
  void post(const std::string &pattern, Handler handler);
  void put(const std::string &pattern, Handler handler);
  void del(const std::string &pattern, Handler handler);

  void addRoute(HttpRequest::Method method, const std::string &pattern,
                Handler handler);

  // 匹配成功返回 true；未匹配时写入 404/405 响应并返回 false
  bool handle(HttpRequest &request, HttpResponse &response);

private:
  struct Route {
    HttpRequest::Method method;
    std::vector<std::string> segments;
    Handler handler;
  };

  static bool matchRoute(const Route &route,
                         const std::vector<std::string> &pathSegments,
                         std::unordered_map<std::string, std::string> &params);
  static void setErrorResponse(HttpResponse &response,
                               HttpResponse::StatusCode code,
                               const std::string &message);

  std::vector<Route> routes_;
};

} // namespace net
} // namespace Tupo
