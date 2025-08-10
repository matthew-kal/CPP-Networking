#pragma once

#include <optional>
#include <string>
#include <unordered_map>

struct HttpRequest {
  std::string method;
  std::string uri;
  std::string version;  // e.g., HTTP/1.1
  std::unordered_map<std::string, std::string> headers;
  std::string body;

  bool keep_alive() const;
  std::optional<std::size_t> content_length() const;
};
