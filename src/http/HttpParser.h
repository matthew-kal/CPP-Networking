#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>

#include "http/HttpRequest.h"

class HttpParser {
 public:
  enum class ParseResult { Incomplete, Complete, Error };

  ParseResult parse(const std::string& data, std::size_t& consumed);

  const HttpRequest& request() const { return request_; }
  void reset();

 private:
  enum class State { RequestLine, Headers, Body, Done, Error };
  State state_{State::RequestLine};
  HttpRequest request_{};
  std::size_t expected_body_length_{0};

  static bool parse_request_line(const std::string& line, HttpRequest& req);
};
