#include "tupo/net/http/Json.h"
#include <gtest/gtest.h>

namespace Tupo {
namespace net {

TEST(JsonTest, ParseObjectAndValues) {
  Json json;
  ASSERT_TRUE(Json::parse(
      "{\"name\":\"dev-1\",\"cpu\":42.5,\"online\":true,\"tags\":[\"a\",\"b\"],"
      "\"extra\":null}",
      &json));

  ASSERT_TRUE(json.isObject());
  EXPECT_EQ(json.size(), 5u);
  ASSERT_TRUE(json.find("name") != nullptr);
  EXPECT_TRUE(json.get("name").isString());
  EXPECT_EQ(json.get("name").asString(), "dev-1");
  EXPECT_TRUE(json.get("cpu").isNumber());
  EXPECT_DOUBLE_EQ(json.get("cpu").asDouble(), 42.5);
  EXPECT_TRUE(json.get("online").asBool());
  ASSERT_TRUE(json.get("tags").isArray());
  EXPECT_EQ(json.get("tags").size(), 2u);
  EXPECT_EQ(json.get("tags").asArray()[1].asString(), "b");
  EXPECT_TRUE(json.get("extra").isNull());
  EXPECT_TRUE(json.get("missing").isNull());
  EXPECT_FALSE(json.contains("missing"));
}

TEST(JsonTest, EscapeAndUnicode) {
  Json json;
  ASSERT_TRUE(Json::parse(
      "\"line\\n\\\"quoted\\\" \\\\ \\u4e2d\\u6587 \\uD83D\\uDE00\"", &json));
  ASSERT_TRUE(json.isString());
  EXPECT_EQ(json.asString(), "line\n\"quoted\" \\ 中文 \xF0\x9F\x98\x80");

  Json parsed;
  ASSERT_TRUE(Json::parse(json.serialize(), &parsed));
  EXPECT_EQ(parsed.asString(), json.asString());
}

TEST(JsonTest, BuildAndSerialize) {
  Json data;
  data.set("name", "dev-1");
  data.set("id", 7);

  Json body;
  body.set("code", 0);
  body.set("message", "ok");
  body.set("data", data);

  EXPECT_EQ(body.serialize(),
            "{\"code\":0,\"data\":{\"id\":7,\"name\":\"dev-1\"},"
            "\"message\":\"ok\"}");

  Json array;
  array.push(1);
  array.push("two");
  array.push(true);
  EXPECT_EQ(array.serialize(), "[1,\"two\",true]");
}

TEST(JsonTest, ParseNumbersAndWhitespace) {
  Json json;
  ASSERT_TRUE(Json::parse(" \r\n{ \"a\" : -1, \"b\" : 1.5e2, \"c\" : 0 } \t", &json));
  EXPECT_EQ(json.get("a").asInt(), -1);
  EXPECT_DOUBLE_EQ(json.get("b").asDouble(), 150.0);
  EXPECT_EQ(json.get("c").asInt(), 0);
}

TEST(JsonTest, RejectInvalidInput) {
  const char *invalid[] = {
      "",
      "{",
      "{\"a\":}",
      "[1,]",
      "{\"a\":1} tail",
      "\"unterminated",
      "\"bad\\escape\"",
      "01",
      "tru",
      "\"\x01\"",
  };
  for (const char *text : invalid) {
    Json json;
    EXPECT_FALSE(Json::parse(text, &json)) << "input: " << text;
  }
  Json json;
  EXPECT_FALSE(Json::parse("{}", nullptr));
}

TEST(JsonTest, SetOnNonObjectIgnored) {
  Json value("text");
  value.set("key", 1);
  EXPECT_TRUE(value.isString());
  EXPECT_EQ(value.asString(), "text");
}

} // namespace net
} // namespace Tupo
