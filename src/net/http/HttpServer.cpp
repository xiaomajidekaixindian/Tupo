#include "tupo/net/http/HttpServer.h"
#include "tupo/base/Logger.h"
#include "tupo/net/Buffer.h"
#include "tupo/net/EventLoop.h"
#include "tupo/net/http/Json.h"
#include <any>

namespace Tupo {
namespace net {

namespace {

std::string trim(const std::string &value) {
  size_t begin = value.find_first_not_of(" \t");
  if (begin == std::string::npos) {
    return "";
  }
  size_t end = value.find_last_not_of(" \t");
  return value.substr(begin, end - begin + 1);
}

bool headerHasClose(const std::optional<std::string> &value) {
  if (!value.has_value()) {
    return false;
  }
  const std::string &text = *value;
  size_t start = 0;
  while (start <= text.size()) {
    size_t comma = text.find(',', start);
    size_t end = comma == std::string::npos ? text.size() : comma;
    std::string token = trim(text.substr(start, end - start));
    for (char &c : token) {
      if (c >= 'A' && c <= 'Z') {
        c = static_cast<char>(c - 'A' + 'a');
      }
    }
    if (token == "close") {
      return true;
    }
    if (comma == std::string::npos) {
      break;
    }
    start = comma + 1;
  }
  return false;
}

} // namespace

HttpServer::HttpServer(EventLoop *loop, const InetAddress &listenAddr,
                       int threadNums)
    : loop_(loop),
      server_(std::make_unique<TcpServer>(loop, listenAddr, threadNums)) {
  server_->setConnectionCallback(
      [this](const TcpConnectionPtr &conn) { this->onConnection(conn); });
  server_->setMessageCallback(
      [this](const TcpConnectionPtr &conn, Buffer &buffer) {
        this->onMessage(conn, buffer);
      });
  server_->setWriteCompleteCallback(
      [this](const TcpConnectionPtr &conn) { this->onWriteComplete(conn); });
}

void HttpServer::start() { server_->start(); }

void HttpServer::stop() { loop_->quit(); }

void HttpServer::onConnection(const TcpConnectionPtr &conn) {
  if (conn->getState() == TcpConnection::kConnected) {
    conn->setContext(HttpSession());
    LOG_INFO << "新连接: " << conn->getPeerAddress().toIpPort();
  } else if (conn->getState() == TcpConnection::kDisconnected) {
    LOG_INFO << "连接关闭: " << conn->getPeerAddress().toIpPort();
  }
}

void HttpServer::onMessage(const TcpConnectionPtr &conn, Buffer &buffer) {
  auto &session = std::any_cast<HttpSession &>(*conn->getMutableContext());

  while (true) {
    if (!session.context.ParseRequest(&buffer, &session.request)) {
      // 协议错误，返回 400 并关闭连接
      HttpResponse response =
          makeErrorResponse(HttpResponse::k400BadRequest, "Bad Request");
      response.setHeader("Connection", "close");
      conn->send(response.serialize());
      conn->shutdown();
      return;
    }

    // 数据不完整时 ParseRequest 也返回 true，必须用 state 判断
    if (session.context.getState() != HttpRequest::kGotAll) {
      return;
    }

    HttpResponse response;
    try {
      router_.handle(session.request, response);
    } catch (const std::exception &e) {
      LOG_ERROR << "HTTP handler 异常: " << e.what();
      response =
          makeErrorResponse(HttpResponse::k500InternalServerError,
                            "Internal Server Error");
    } catch (...) {
      LOG_ERROR << "HTTP handler 未知异常";
      response =
          makeErrorResponse(HttpResponse::k500InternalServerError,
                            "Internal Server Error");
    }

    bool closeAfter =
        headerHasClose(session.request.getHeader("Connection")) ||
        headerHasClose(response.getHeader("Connection"));
    if (closeAfter) {
      response.setHeader("Connection", "close");
    }
    conn->send(response.serialize());

    session.context.reset();
    session.request = HttpRequest();

    if (closeAfter) {
      conn->shutdown();
      return;
    }

    // 处理同一个包里粘着的下一个请求
    if (buffer.readableBytes() == 0) {
      return;
    }
  }
}

void HttpServer::onWriteComplete(const TcpConnectionPtr &conn) {
  LOG_INFO << "[发送完成] " << conn->getPeerAddress().toIpPort();
}

HttpResponse HttpServer::makeErrorResponse(HttpResponse::StatusCode code,
                                           const std::string &message) {
  HttpResponse response;
  response.setStatusCode(code);
  response.setHeader("Content-Type", "application/json");
  Json body;
  body.set("code", static_cast<int>(code));
  body.set("message", message);
  response.setBody(body.serialize());
  return response;
}

} // namespace net
} // namespace Tupo
