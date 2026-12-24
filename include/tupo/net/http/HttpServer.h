#pragma once
#include "tupo/net/InetAddress.h"
#include "tupo/net/TcpServer.h"
#include "tupo/net/http/HttpContext.h"
#include "tupo/net/http/HttpRequest.h"
#include "tupo/net/http/HttpResponse.h"
#include "tupo/net/http/HttpRouter.h"
#include <memory>
#include <utility>

namespace Tupo {
namespace net {

class EventLoop;
class Buffer;

class HttpServer {
public:
  HttpServer(EventLoop *loop, const InetAddress &listenAddr,
             int threadNums = 0);

  void start();
  void stop();

  HttpRouter &router() { return router_; }
  const HttpRouter &router() const { return router_; }

  void get(const std::string &pattern, HttpRouter::Handler handler) {
    router_.get(pattern, std::move(handler));
  }
  void post(const std::string &pattern, HttpRouter::Handler handler) {
    router_.post(pattern, std::move(handler));
  }
  void put(const std::string &pattern, HttpRouter::Handler handler) {
    router_.put(pattern, std::move(handler));
  }
  void del(const std::string &pattern, HttpRouter::Handler handler) {
    router_.del(pattern, std::move(handler));
  }

private:
  struct HttpSession {
    HttpContext context;
    HttpRequest request;
  };

  using TcpConnectionPtr = TcpConnection::TcpConnectionPtr;

  void onConnection(const TcpConnectionPtr &conn);
  void onMessage(const TcpConnectionPtr &conn, Buffer &buffer);
  void onWriteComplete(const TcpConnectionPtr &conn);
  static HttpResponse makeErrorResponse(HttpResponse::StatusCode code,
                                        const std::string &message);

  EventLoop *loop_;
  std::unique_ptr<TcpServer> server_;
  HttpRouter router_;
};

} // namespace net
} // namespace Tupo
