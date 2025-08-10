#include <gtest/gtest.h>

#include "http/HttpParser.h"

TEST(HttpParserTest, ParsesSimpleGet) {
  HttpParser parser;
  std::string data = "GET / HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n";
  std::size_t consumed = 0;
  auto res = parser.parse(data, consumed);
  EXPECT_EQ(res, HttpParser::ParseResult::Complete);
  EXPECT_EQ(consumed, data.size());
  const auto& req = parser.request();
  EXPECT_EQ(req.method, "GET");
  EXPECT_EQ(req.uri, "/");
  EXPECT_EQ(req.version, "HTTP/1.1");
  EXPECT_TRUE(req.keep_alive());
}

TEST(HttpParserTest, ParsesPostWithBody) {
  HttpParser parser;
  std::string data =
      "POST /submit HTTP/1.1\r\nHost: localhost\r\nContent-Length: 5\r\n\r\nhello";
  std::size_t consumed = 0;
  auto res = parser.parse(data, consumed);
  EXPECT_EQ(res, HttpParser::ParseResult::Complete);
  EXPECT_EQ(consumed, data.size());
  const auto& req = parser.request();
  EXPECT_EQ(req.method, "POST");
  EXPECT_EQ(req.uri, "/submit");
  EXPECT_EQ(req.body, "hello");
}

TEST(HttpParserTest, IncompleteRequest) {
  HttpParser parser;
  std::string data = "GET / HTTP/1.1\r\nHost: localhost\r\n"; // missing CRLFCRLF
  std::size_t consumed = 0;
  auto res = parser.parse(data, consumed);
  EXPECT_EQ(res, HttpParser::ParseResult::Incomplete);
}
