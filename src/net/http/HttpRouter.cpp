#include "tupo/net/http/HttpRouter.h"
#include "tupo/net/http/Json.h"

namespace Tupo {
namespace net {

namespace {

int hexValue(char c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }
  if (c >= 'A' && c <= 'F') {
    return c - 'A' + 10;
  }
  return -1;
}

std::string urlDecode(const std::string &value, bool plusAsSpace) {
  std::string result;
  result.reserve(value.size());
  for (size_t i = 0; i < value.size(); ++i) {
    char c = value[i];
    if (c == '%' && i + 2 < value.size()) {
      int high = hexValue(value[i + 1]);
      int low = hexValue(value[i + 2]);
      if (high >= 0 && low >= 0) {
        result.push_back(static_cast<char>((high << 4) | low));
        i += 2;
        continue;
      }
    }
    if (plusAsSpace && c == '+') {
      result.push_back(' ');
    } else {
      result.push_back(c);
    }
  }
  return result;
}

std::vector<std::string> splitPath(const std::string &path, bool decode) {
  std::vector<std::string> segments;
  size_t i = 0;
  while (i < path.size()) {
    if (path[i] == '/') {
      ++i;
      continue;
    }
    size_t j = path.find('/', i);
    if (j == std::string::npos) {
      j = path.size();
    }
    std::string segment = path.substr(i, j - i);
    if (decode) {
      segment = urlDecode(segment, false);
    }
    segments.push_back(segment);
    i = j;
  }
  return segments;
}

void parseQuery(const std::string &query, HttpRequest &request) {
  size_t start = 0;
  while (start < query.size()) {
    size_t amp = query.find('&', start);
    size_t end = amp == std::string::npos ? query.size() : amp;
    if (end > start) {
      std::string pair = query.substr(start, end - start);
      size_t eq = pair.find('=');
      std::string key = eq == std::string::npos ? pair : pair.substr(0, eq);
      std::string value = eq == std::string::npos ? "" : pair.substr(eq + 1);
      if (!key.empty()) {
        request.setQueryParam(urlDecode(key, true), urlDecode(value, true));
      }
    }
    if (amp == std::string::npos) {
      break;
    }
    start = amp + 1;
  }
}

} // namespace

HttpRouter::HttpRouter() {}

void HttpRouter::get(const std::string &pattern, Handler handler) {
  addRoute(HttpRequest::kGet, pattern, std::move(handler));
}

void HttpRouter::post(const std::string &pattern, Handler handler) {
  addRoute(HttpRequest::kPost, pattern, std::move(handler));
}

void HttpRouter::put(const std::string &pattern, Handler handler) {
  addRoute(HttpRequest::kPut, pattern, std::move(handler));
}

void HttpRouter::del(const std::string &pattern, Handler handler) {
  addRoute(HttpRequest::kDelete, pattern, std::move(handler));
}

void HttpRouter::addRoute(HttpRequest::Method method,
                          const std::string &pattern, Handler handler) {
  Route route;
  route.method = method;
  route.segments = splitPath(pattern, false);
  route.handler = std::move(handler);
  routes_.push_back(std::move(route));
}

bool HttpRouter::handle(HttpRequest &request, HttpResponse &response) {
  request.clearPathParams();
  request.clearQueryParams();

  std::string target = request.path();
  std::string pathPart = target;
  std::string queryPart;
  size_t question = target.find('?');
  if (question != std::string::npos) {
    pathPart = target.substr(0, question);
    queryPart = target.substr(question + 1);
  }
  parseQuery(queryPart, request);

  std::vector<std::string> pathSegments = splitPath(pathPart, true);
  bool pathMatched = false;
  for (const auto &route : routes_) {
    std::unordered_map<std::string, std::string> params;
    if (!matchRoute(route, pathSegments, params)) {
      continue;
    }
    pathMatched = true;
    if (route.method != request.getMethod()) {
      continue;
    }
    for (const auto &pair : params) {
      request.setPathParam(pair.first, pair.second);
    }
    if (route.handler) {
      route.handler(request, response);
    }
    return true;
  }

  if (pathMatched) {
    setErrorResponse(response, HttpResponse::k405MethodNotAllowed,
                     "Method Not Allowed");
  } else {
    setErrorResponse(response, HttpResponse::k404NotFound, "Not Found");
  }
  return false;
}

bool HttpRouter::matchRoute(
    const Route &route, const std::vector<std::string> &pathSegments,
    std::unordered_map<std::string, std::string> &params) {
  if (route.segments.size() != pathSegments.size()) {
    return false;
  }
  params.clear();
  for (size_t i = 0; i < route.segments.size(); ++i) {
    const std::string &pattern = route.segments[i];
    if (pattern.size() >= 2 && pattern.front() == '{' &&
        pattern.back() == '}') {
      std::string name = pattern.substr(1, pattern.size() - 2);
      if (name.empty() || pathSegments[i].empty()) {
        return false;
      }
      params[name] = pathSegments[i];
    } else if (pattern != pathSegments[i]) {
      return false;
    }
  }
  return true;
}

void HttpRouter::setErrorResponse(HttpResponse &response,
                                  HttpResponse::StatusCode code,
                                  const std::string &message) {
  response.setStatusCode(code);
  response.setHeader("Content-Type", "application/json");
  Json body;
  body.set("code", static_cast<int>(code));
  body.set("message", message);
  response.setBody(body.serialize());
}

} // namespace net
} // namespace Tupo
