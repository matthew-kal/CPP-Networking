#include "http/HttpRequest.h"

#include <algorithm>

static std::string to_lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

bool HttpRequest::keep_alive() const {
  auto it = headers.find("Connection");
  if (it == headers.end()) {
    return true;
  }
  return to_lower(it->second) != "close";
}

std::optional<std::size_t> HttpRequest::content_length() const {
  auto it = headers.find("Content-Length");
  if (it == headers.end()) return std::nullopt;
  try {
    return static_cast<std::size_t>(std::stoul(it->second));
  } catch (...) {
    return std::nullopt;
  }
}
