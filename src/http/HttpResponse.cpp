#include "http/HttpResponse.h"

#include <chrono>
#include <ctime>
#include <iomanip>

static std::string http_date() {
  auto now = std::chrono::system_clock::now();
  std::time_t now_time = std::chrono::system_clock::to_time_t(now);
  std::tm tm_buf{};
#ifdef _WIN32
  gmtime_s(&tm_buf, &now_time);
#else
  gmtime_r(&now_time, &tm_buf);
#endif
  char buf[128];
  std::strftime(buf, sizeof(buf), "%a, %d %b %Y %H:%M:%S GMT", &tm_buf);
  return std::string(buf);
}

std::string HttpResponse::to_string(bool keep_alive) const {
  std::ostringstream oss;
  oss << "HTTP/1.1 " << status_code << ' ' << reason << "\r\n";
  oss << "Date: " << http_date() << "\r\n";
  oss << "Connection: " << (keep_alive ? "keep-alive" : "close") << "\r\n";
  if (headers.find("Content-Length") == headers.end()) {
    oss << "Content-Length: " << body.size() << "\r\n";
  }
  for (const auto& [k, v] : headers) {
    oss << k << ": " << v << "\r\n";
  }
  oss << "\r\n";
  oss << body;
  return oss.str();
}
