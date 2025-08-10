#include "http/Router.h"

#include <algorithm>

namespace {
static std::string to_upper(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return s;
}
}

std::string Router::key(const std::string& method, const std::string& path) {
  return to_upper(method) + " " + path;
}

void Router::get(const std::string& path, Handler handler) { routes_[key("GET", path)] = std::move(handler); }
void Router::post(const std::string& path, Handler handler) { routes_[key("POST", path)] = std::move(handler); }

bool Router::dispatch(const HttpRequest& req, HttpResponse& res) const {
  auto it = routes_.find(key(req.method, req.uri));
  if (it == routes_.end()) return false;
  res = it->second(req);
  return true;
}
