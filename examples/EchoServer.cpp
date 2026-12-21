#include "tupo/base/Logger.h"
#include "tupo/net/Buffer.h"
#include "tupo/net/EventLoop.h"
#include "tupo/net/InetAddress.h"
#include "tupo/net/TcpConnection.h"
#include "tupo/net/TcpServer.h"
#include "tupo/net/http/HttpContext.h"
#include "tupo/net/http/HttpRequest.h"
#include "tupo/net/http/HttpResponse.h"
#include <csignal>
class EchoServer {
public:
  EchoServer(Tupo::net::EventLoop *loop, const Tupo::net::InetAddress &addr,
             int threadNums = 0)
      : loop_(loop), server_(std::make_unique<Tupo::net::TcpServer>(
                         loop, addr, threadNums)) {
    server_->setConnectionCallback(
        [this](const Tupo::net::TcpConnection::TcpConnectionPtr &conn) {
          this->onConnection(conn);
        });
    server_->setMessageCallback(
        [this](const Tupo::net::TcpConnection::TcpConnectionPtr &conn,
               Tupo::net::Buffer &buffer) { this->onMessage(conn, buffer); });
    server_->setWriteCompleteCallback(
        [this](const Tupo::net::TcpConnection::TcpConnectionPtr &conn) {
          this->onWriteComplete(conn);
        });
  }

  void start() { server_->start(); }

  void stop() { loop_->quit(); }

private:
  struct HttpSession {
    Tupo::net::HttpContext context;
    Tupo::net::HttpRequest request;
  };

  void onConnection(const Tupo::net::TcpConnection::TcpConnectionPtr conn) {
    if (conn->getState() == Tupo::net::TcpConnection::kConnected) {
      conn->setContext(HttpSession());
      LOG_INFO << "新连接: " << conn->getPeerAddress().toIpPort();
    } else if (conn->getState() == Tupo::net::TcpConnection::kDisconnected) {
      LOG_INFO << "连接关闭: " << conn->getPeerAddress().toIpPort();
    }
  }

  void onMessage(const Tupo::net::TcpConnection::TcpConnectionPtr conn,
                 Tupo::net::Buffer &buffer) {
    // ★ 取引用，不是副本
    auto &session =
        std::any_cast<HttpSession &>(*conn->getMutableContext());

    while (true) {
      if (!session.context.ParseRequest(&buffer, &session.request)) {
        // 返回 false = 协议错误（不是数据不够）
        std::string bad = "HTTP/1.1 400 Bad Request\r\n"
                          "Content-Length: 11\r\n"
                          "Connection: close\r\n"
                          "\r\n"
                          "Bad Request";
        conn->send(bad);
        conn->shutdown();
        return;
      }

      // ★ 数据不完整时 ParseRequest 也返回 true，必须用 state 判断
      if (session.context.getState() != Tupo::net::HttpRequest::kGotAll) {
        return; // 半包，等下次数据到达
      }

      std::string response = "HTTP/1.1 200 OK\r\n"
                             "Content-Length: 13\r\n"
                             "Connection: keep-alive\r\n"
                             "\r\n"
                             "Hello, World!";
      conn->send(response);

      session.context.reset(); // ★ keep-alive：复位，准备解析下一个请求
      session.request = Tupo::net::HttpRequest();

      // 处理同一个包里粘着的下一个请求
      if (buffer.readableBytes() == 0) {
        return;
      }
    }
  }

  void onWriteComplete(const Tupo::net::TcpConnection::TcpConnectionPtr conn) {
    LOG_INFO << "[发送完成] " << conn->getPeerAddress().toIpPort();
  }

  void onClose(const Tupo::net::TcpConnection::TcpConnectionPtr conn) {
    LOG_INFO << "[关闭] " << conn->getPeerAddress().toIpPort() << " 连接已关闭";
  }
  Tupo::net::EventLoop *loop_;
  std::unique_ptr<Tupo::net::TcpServer> server_;
};

std::atomic<bool> g_running{true};
EchoServer *g_echoServer = nullptr;

void signalHandler(int signal) {
  if (signal == SIGINT || signal == SIGTERM) {
    LOG_INFO << "收到停止信号，正在关闭服务器...";
    g_running = false;
    if (g_echoServer) {
      g_echoServer->stop(); // 停止服务器
    }
  }
}

int main(int argc, char *argv[]) {
  // 默认端口
  uint16_t port = 8080;

  // 解析命令行参数
  if (argc > 1) {
    port = static_cast<uint16_t>(std::stoi(argv[1]));
  }

  // 注册信号处理
  signal(SIGINT, signalHandler);
  signal(SIGTERM, signalHandler);

  LOG_INFO << "=== Tupo Echo Server ===";
  LOG_INFO << "端口: " << port;
  LOG_INFO << "按 Ctrl+C 停止服务器";
  LOG_INFO << "=========================";

  Tupo::net::EventLoop loop;
  Tupo::net::InetAddress listenAddr(port);
  EchoServer echoServer(&loop, listenAddr, 4);
  g_echoServer = &echoServer;
  try {
    echoServer.start();
    loop.loop(); // 进入事件循环
  } catch (const std::exception &e) {
    LOG_ERROR << "错误: " << e.what();
    return 1;
  }
}