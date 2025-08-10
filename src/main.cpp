#include "Server.h"

#include <cstdlib>

int main(int argc, char** argv) {
  int port = 8080;
  if (argc > 1) {
    port = std::atoi(argv[1]);
    if (port <= 0) port = 8080;
  }

  Server server(port);
  server.set_static_dir("public");

  Router router;
  router.get("/", [](const HttpRequest& req) {
    HttpResponse res;
    res.status_code = 200;
    res.reason = "OK";
    res.headers["Content-Type"] = "text/html; charset=utf-8";
    res.body = "<html><body><h1>Welcome</h1><p>CPP kqueue HTTP/1.1 server running.</p></body></html>";
    return res;
  });

  router.get("/api/data", [](const HttpRequest& req) {
    HttpResponse res;
    res.status_code = 200;
    res.reason = "OK";
    res.headers["Content-Type"] = "application/json";
    res.body = "{\"message\":\"Hello from API\"}";
    return res;
  });

  router.post("/submit", [](const HttpRequest& req) {
    HttpResponse res;
    res.status_code = 200;
    res.reason = "OK";
    res.headers["Content-Type"] = "application/json";
    res.body = std::string("{\"received\": ") + std::to_string(req.body.size()) + "}";
    return res;
  });

  server.set_router(router);
  server.run();
  return 0;
}
