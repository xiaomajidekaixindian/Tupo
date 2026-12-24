#include "tupo/base/Logger.h"
#include "tupo/net/EventLoop.h"
#include "tupo/net/InetAddress.h"
#include "tupo/net/http/HttpRequest.h"
#include "tupo/net/http/HttpResponse.h"
#include "tupo/net/http/HttpServer.h"
#include "tupo/net/http/Json.h"
#include <csignal>

Tupo::net::HttpServer *g_server = nullptr;

void signalHandler(int signal) {
  if (signal == SIGINT || signal == SIGTERM) {
    LOG_INFO << "收到停止信号，正在关闭服务器...";
    if (g_server != nullptr) {
      g_server->stop();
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
  Tupo::net::HttpServer server(&loop, listenAddr, 4);

  server.get("/", [](const Tupo::net::HttpRequest &,
                     Tupo::net::HttpResponse &response) {
    response.setBody("Hello, World!");
  });

  server.get("/hello/{name}",
             [](const Tupo::net::HttpRequest &request,
                Tupo::net::HttpResponse &response) {
               auto name = request.getPathParam("name");
               response.setHeader("Content-Type", "application/json");
               Tupo::net::Json body;
               body.set("code", 0);
               body.set("message", "ok");
               body.set("name", name.has_value() ? *name : "world");
               response.setBody(body.serialize());
             });

  g_server = &server;
  try {
    server.start();
    loop.loop(); // 进入事件循环
  } catch (const std::exception &e) {
    LOG_ERROR << "错误: " << e.what();
    return 1;
  }
}
