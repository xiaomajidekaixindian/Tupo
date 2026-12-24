#include "tupo/net/http/HttpRouter.h"
#include <gtest/gtest.h>

namespace Tupo {
namespace net {

class HttpRouterTest : public ::testing::Test {
protected:
  HttpRouter router;
  HttpRequest request;
  HttpResponse response;
};

TEST_F(HttpRouterTest, StaticRouteAndQueryParams) {
  router.get("/api/devices",
             [](const HttpRequest &req, HttpResponse &resp) {
               EXPECT_TRUE(req.getPathParam("id").has_value() == false);
               auto status = req.getQueryParam("status");
               auto keyword = req.getQueryParam("keyword");
               ASSERT_TRUE(status.has_value());
               ASSERT_TRUE(keyword.has_value());
               EXPECT_EQ(*status, "online");
               EXPECT_EQ(*keyword, "a b");
               EXPECT_FALSE(req.getQueryParam("missing").has_value());
               resp.setBody("devices");
             });

  request.setMethod(HttpRequest::kGet);
  request.setPath("/api/devices?status=online&keyword=a+b");
  EXPECT_TRUE(router.handle(request, response));
  EXPECT_EQ(response.statusCode(), HttpResponse::k200Ok);
  EXPECT_EQ(response.body(), "devices");
}

TEST_F(HttpRouterTest, PathParamsAndDecoding) {
  router.get("/api/devices/{id}/metrics",
             [](const HttpRequest &req, HttpResponse &resp) {
               auto id = req.getPathParam("id");
               ASSERT_TRUE(id.has_value());
               EXPECT_EQ(*id, "dev-1");
               resp.setBody("metrics:" + *id);
             });

  request.setMethod(HttpRequest::kGet);
  request.setPath("/api/devices/dev%2D1/metrics");
  EXPECT_TRUE(router.handle(request, response));
  EXPECT_EQ(response.body(), "metrics:dev-1");
}

TEST_F(HttpRouterTest, PathParamsRequireNonEmptySegment) {
  router.get("/api/devices/{id}", [](const HttpRequest &, HttpResponse &resp) {
    resp.setBody("found");
  });

  request.setMethod(HttpRequest::kGet);
  request.setPath("/api/devices");
  EXPECT_FALSE(router.handle(request, response));
  EXPECT_EQ(response.statusCode(), HttpResponse::k404NotFound);
}

TEST_F(HttpRouterTest, NotFound) {
  router.get("/api/devices", [](const HttpRequest &, HttpResponse &resp) {
    resp.setBody("devices");
  });

  request.setMethod(HttpRequest::kGet);
  request.setPath("/api/alerts");
  EXPECT_FALSE(router.handle(request, response));
  EXPECT_EQ(response.statusCode(), HttpResponse::k404NotFound);
  EXPECT_EQ(response.getHeader("Content-Type"), "application/json");
  EXPECT_TRUE(response.body().find("\"code\":404") != std::string::npos);
}

TEST_F(HttpRouterTest, MethodNotAllowed) {
  router.get("/api/devices", [](const HttpRequest &, HttpResponse &resp) {
    resp.setBody("devices");
  });

  request.setMethod(HttpRequest::kPost);
  request.setPath("/api/devices");
  EXPECT_FALSE(router.handle(request, response));
  EXPECT_EQ(response.statusCode(), HttpResponse::k405MethodNotAllowed);
  EXPECT_TRUE(response.body().find("\"code\":405") != std::string::npos);
}

TEST_F(HttpRouterTest, SamePathDifferentMethods) {
  router.get("/api/devices", [](const HttpRequest &, HttpResponse &resp) {
    resp.setBody("list");
  });
  router.post("/api/devices", [](const HttpRequest &, HttpResponse &resp) {
    resp.setBody("created");
  });
  router.del("/api/devices/{id}",
             [](const HttpRequest &req, HttpResponse &resp) {
               auto id = req.getPathParam("id");
               resp.setBody("deleted:" + (id.has_value() ? *id : ""));
             });

  request.setMethod(HttpRequest::kPost);
  request.setPath("/api/devices");
  EXPECT_TRUE(router.handle(request, response));
  EXPECT_EQ(response.body(), "created");

  request.setMethod(HttpRequest::kDelete);
  request.setPath("/api/devices/5");
  EXPECT_TRUE(router.handle(request, response));
  EXPECT_EQ(response.body(), "deleted:5");

  request.setMethod(HttpRequest::kPut);
  request.setPath("/api/devices");
  EXPECT_FALSE(router.handle(request, response));
  EXPECT_EQ(response.statusCode(), HttpResponse::k405MethodNotAllowed);
}

TEST_F(HttpRouterTest, TrailingSlashAndEncodedQuery) {
  router.get("/api/devices", [](const HttpRequest &req, HttpResponse &resp) {
    auto keyword = req.getQueryParam("keyword");
    ASSERT_TRUE(keyword.has_value());
    resp.setBody(*keyword);
  });

  request.setMethod(HttpRequest::kGet);
  request.setPath("/api/devices/?keyword=%E8%AE%BE%E5%A4%87");
  EXPECT_TRUE(router.handle(request, response));
  EXPECT_EQ(response.body(), "设备");
}

TEST_F(HttpRouterTest, StaleParamsClearedBetweenCalls) {
  router.get("/api/devices/{id}", [](const HttpRequest &req,
                                     HttpResponse &resp) {
    EXPECT_TRUE(req.getPathParam("id").has_value());
    resp.setBody("ok");
  });
  router.get("/api/health", [](const HttpRequest &req, HttpResponse &resp) {
    EXPECT_FALSE(req.getPathParam("id").has_value());
    resp.setBody("healthy");
  });

  request.setMethod(HttpRequest::kGet);
  request.setPath("/api/devices/1");
  EXPECT_TRUE(router.handle(request, response));

  request.setPath("/api/health?status=ok");
  EXPECT_TRUE(router.handle(request, response));
  EXPECT_FALSE(request.getPathParam("id").has_value());
  auto status = request.getQueryParam("status");
  ASSERT_TRUE(status.has_value());
  EXPECT_EQ(*status, "ok");
}

} // namespace net
} // namespace Tupo
