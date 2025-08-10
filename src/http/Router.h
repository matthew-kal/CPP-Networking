#pragma once

#include <functional>
#include <string>
#include <unordered_map>

#include "http/HttpRequest.h"
#include "http/HttpResponse.h"

class Router {
 public:
  using Handler = std::function<HttpResponse(const HttpRequest&)>;

  void get(const std::string& path, Handler handler);
  void post(const std::string& path, Handler handler);

  bool dispatch(const HttpRequest& req, HttpResponse& res) const;

 private:
  std::unordered_map<std::string, Handler> routes_;
  static std::string key(const std::string& method, const std::string& path);
};
