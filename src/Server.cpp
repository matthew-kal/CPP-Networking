#include "Server.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/event.h>
#include <sys/socket.h>

#include <cerrno>
#include <csignal>
#include <cstring>
#include <fstream>
#include <sstream>

namespace {

static bool set_reuseaddr(int fd) {
  int opt = 1;
  return setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == 0;
}

}  // namespace

Server::Server(int port, std::size_t workers) : port_(port), pool_(workers) {}

Server::~Server() { stop(); }

void Server::set_static_dir(const std::string& dir) { static_dir_ = dir; }

void Server::set_router(const Router& router) { router_ = router; }

int Server::create_listen_socket(int port) {
  int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) {
    perror("socket");
    return -1;
  }
  set_reuseaddr(fd);

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = INADDR_ANY;
  addr.sin_port = htons(static_cast<uint16_t>(port));

  if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
    perror("bind");
    close(fd);
    return -1;
  }
  if (listen(fd, SOMAXCONN) < 0) {
    perror("listen");
    close(fd);
    return -1;
  }
  return fd;
}

void Server::handle_accept(int fd) {
  while (true) {
    sockaddr_in cli{};
    socklen_t len = sizeof(cli);
    int cfd = accept(fd, reinterpret_cast<sockaddr*>(&cli), &len);
    if (cfd < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) break;
      perror("accept");
      break;
    }
    loop_.add_client_socket(cfd);
    utils::Logger::instance().info("Accepted connection fd=" + std::to_string(cfd));
  }
}

void Server::on_read_ready(int fd, ConnectionBuffer& conn) {
  char buf[8192];
  while (true) {
    ssize_t n = ::read(fd, buf, sizeof(buf));
    if (n > 0) {
      conn.read_buffer.append(buf, static_cast<size_t>(n));
    } else if (n == 0) {
      loop_.remove_fd(fd);
      return;
    } else {
      if (errno == EAGAIN || errno == EWOULDBLOCK) break;
      perror("read");
      loop_.remove_fd(fd);
      return;
    }
  }

  HttpParser& parser = parsers_[fd];
  while (!conn.read_buffer.empty()) {
    std::size_t consumed = 0;
    auto result = parser.parse(conn.read_buffer, consumed);
    if (consumed > 0) {
      conn.read_buffer.erase(0, consumed);
    }
    if (result == HttpParser::ParseResult::Incomplete) break;
    if (result == HttpParser::ParseResult::Error) {
      HttpResponse res;
      res.status_code = 400; res.reason = "Bad Request";
      res.body = "Bad Request";
      conn.write_buffer += res.to_string(false);
      conn.keep_alive = false;
      break;
    }
    // Complete request
    HttpRequest request = parser.request();
    parser.reset();

    pool_.enqueue([this, fd, request]() {
      HttpResponse res;
      bool handled = router_.dispatch(request, res);
      if (!handled) {
        // Try static
        if (!serve_static(request.uri, res)) {
          res.status_code = 404; res.reason = "Not Found";
          res.headers["Content-Type"] = "text/plain; charset=utf-8";
          res.body = "Not Found";
        }
      }
      bool keep = request.keep_alive();
      std::string serialized = res.to_string(keep);

      loop_.post([this, fd, keep, serialized]() {
        auto* conn_state2 = loop_.get_connection(fd);
        if (!conn_state2) return;
        conn_state2->write_buffer.append(serialized);
        conn_state2->keep_alive = keep;
        loop_.enable_write(fd, true);
      });
    });
  }
}

void Server::on_write_ready(int fd, ConnectionBuffer& conn) {
  while (!conn.write_buffer.empty()) {
    ssize_t n = ::write(fd, conn.write_buffer.data(), conn.write_buffer.size());
    if (n > 0) {
      conn.write_buffer.erase(0, static_cast<size_t>(n));
    } else {
      if (errno == EAGAIN || errno == EWOULDBLOCK) return;
      perror("write");
      loop_.remove_fd(fd);
      return;
    }
  }
  if (conn.write_buffer.empty()) {
    if (!conn.keep_alive) {
      loop_.remove_fd(fd);
    } else {
      loop_.enable_write(fd, false);
    }
  }
}

std::unordered_map<std::string, std::string> Server::mime_types() {
  return {
      {".html", "text/html; charset=utf-8"}, {".htm", "text/html; charset=utf-8"},
      {".css", "text/css"},       {".js", "application/javascript"},
      {".json", "application/json"}, {".png", "image/png"},
      {".jpg", "image/jpeg"},       {".jpeg", "image/jpeg"},
      {".gif", "image/gif"},         {".txt", "text/plain; charset=utf-8"}};
}

std::string Server::detect_mime(const std::string& path) {
  auto pos = path.find_last_of('.');
  if (pos == std::string::npos) return "application/octet-stream";
  std::string ext = path.substr(pos);
  auto map = mime_types();
  auto it = map.find(ext);
  if (it != map.end()) return it->second;
  return "application/octet-stream";
}

bool Server::serve_static(const std::string& uri, HttpResponse& res) {
  std::string rel = uri == "/" ? "/index.html" : uri;
  std::filesystem::path file = std::filesystem::path(static_dir_) / rel.substr(1);
  std::error_code ec;
  if (!std::filesystem::exists(file, ec) || !std::filesystem::is_regular_file(file, ec)) {
    return false;
  }
  std::ifstream ifs(file, std::ios::binary);
  if (!ifs) return false;
  std::ostringstream oss;
  oss << ifs.rdbuf();
  res.status_code = 200;
  res.reason = "OK";
  res.body = oss.str();
  res.headers["Content-Type"] = detect_mime(file.string());
  return true;
}

void Server::run() {
  server_fd_ = create_listen_socket(port_);
  if (server_fd_ < 0) throw std::runtime_error("Failed to create listen socket");
  loop_.add_server_socket(server_fd_);
  loop_.set_accept_callback([this](int fd) { handle_accept(fd); });
  loop_.set_read_callback([this](int fd, ConnectionBuffer& conn) { on_read_ready(fd, conn); });

  loop_.set_write_callback([this](int fd, ConnectionBuffer& conn) { on_write_ready(fd, conn); });

  utils::Logger::instance().info("Server listening on port " + std::to_string(port_));
  loop_.run();
}

void Server::stop() {
  loop_.stop();
  if (server_fd_ >= 0) {
    close(server_fd_);
    server_fd_ = -1;
  }
}
