#include <gtest/gtest.h>

#include "http/Router.h"

TEST(RouterTest, GetDispatch) {
  Router r;
  r.get("/hello", [](const HttpRequest&) {
    HttpResponse res; res.body = "world"; return res; });
  HttpRequest req; req.method = "GET"; req.uri = "/hello"; req.version = "HTTP/1.1";
  HttpResponse res;
  bool ok = r.dispatch(req, res);
  EXPECT_TRUE(ok);
  EXPECT_EQ(res.body, "world");
}

TEST(RouterTest, PostDispatch) {
  Router r;
  r.post("/sum", [](const HttpRequest& req) {
    HttpResponse res; res.body = req.body; return res; });
  HttpRequest req; req.method = "POST"; req.uri = "/sum"; req.version = "HTTP/1.1"; req.body = "10";
  HttpResponse res;
  bool ok = r.dispatch(req, res);
  EXPECT_TRUE(ok);
  EXPECT_EQ(res.body, "10");
}

TEST(RouterTest, NotFound) {
  Router r;
  HttpRequest req; req.method = "GET"; req.uri = "/missing"; req.version = "HTTP/1.1";
  HttpResponse res; res.status_code = 0;
  bool ok = r.dispatch(req, res);
  EXPECT_FALSE(ok);
}
