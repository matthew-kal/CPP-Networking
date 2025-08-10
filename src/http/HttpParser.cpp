#include "http/HttpParser.h"

#include <algorithm>
#include <cctype>

namespace {

static inline std::string trim(const std::string& s) {
  std::size_t start = 0;
  while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
  std::size_t end = s.size();
  while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
  return s.substr(start, end - start);
}

static inline std::string to_lower_copy(const std::string& s) {
  std::string r = s;
  std::transform(r.begin(), r.end(), r.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return r;
}

}

bool HttpParser::parse_request_line(const std::string& line, HttpRequest& req) {
  auto sp1 = line.find(' ');
  auto sp2 = line.find(' ', sp1 == std::string::npos ? 0 : sp1 + 1);
  if (sp1 == std::string::npos || sp2 == std::string::npos) return false;
  req.method = line.substr(0, sp1);
  req.uri = line.substr(sp1 + 1, sp2 - sp1 - 1);
  req.version = line.substr(sp2 + 1);
  if (req.version != "HTTP/1.1") return false;
  return true;
}

HttpParser::ParseResult HttpParser::parse(const std::string& data, std::size_t& consumed) {
  consumed = 0;
  while (true) {
    if (state_ == State::RequestLine || state_ == State::Headers) {
      auto pos = data.find("\r\n", consumed);
      if (pos == std::string::npos) return ParseResult::Incomplete;
      std::string line = data.substr(consumed, pos - consumed);
      consumed = pos + 2;
      if (state_ == State::RequestLine) {
        if (!parse_request_line(line, request_)) {
          state_ = State::Error;
          return ParseResult::Error;
        }
        state_ = State::Headers;
      } else {
        if (line.empty()) {
          // end of headers
          auto clIt = request_.headers.find("Content-Length");
          if (clIt != request_.headers.end()) {
            try {
              expected_body_length_ = static_cast<std::size_t>(std::stoul(clIt->second));
            } catch (...) {
              state_ = State::Error;
              return ParseResult::Error;
            }
          } else {
            expected_body_length_ = 0;
          }
          if (expected_body_length_ == 0) {
            state_ = State::Done;
            return ParseResult::Complete;
          } else {
            state_ = State::Body;
          }
        } else {
          auto colon = line.find(":");
          if (colon == std::string::npos) {
            state_ = State::Error;
            return ParseResult::Error;
          }
          std::string name = line.substr(0, colon);
          std::string value = trim(line.substr(colon + 1));
          request_.headers[name] = value;
        }
      }
    } else if (state_ == State::Body) {
      std::size_t available = data.size() - consumed;
      std::size_t to_copy = std::min(expected_body_length_ - request_.body.size(), available);
      request_.body.append(data.data() + consumed, to_copy);
      consumed += to_copy;
      if (request_.body.size() >= expected_body_length_) {
        state_ = State::Done;
        return ParseResult::Complete;
      }
      return ParseResult::Incomplete;
    } else if (state_ == State::Done) {
      return ParseResult::Complete;
    } else {
      return ParseResult::Error;
    }
  }
}

void HttpParser::reset() {
  state_ = State::RequestLine;
  request_ = HttpRequest{};
  expected_body_length_ = 0;
}
