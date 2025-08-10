#pragma once

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <filesystem>
#include <string>
#include <unordered_map>

#include "EventLoop.h"
#include "ThreadPool.h"
#include "http/HttpParser.h"
#include "http/Router.h"
#include "utils/Logger.h"

class Server {
 public:
  explicit Server(int port = 8080, std::size_t workers = 4);
  ~Server();

  void set_static_dir(const std::string& dir);
  void set_router(const Router& router);
  void run();
  void stop();

 private:
  int port_;
  int server_fd_ = -1;
  EventLoop loop_;
  ThreadPool pool_;
  Router router_;
  std::string static_dir_ = "public";

  // Per-connection parser states
  std::unordered_map<int, HttpParser> parsers_;

  static int create_listen_socket(int port);
  void handle_accept(int fd);
  void on_read_ready(int fd, ConnectionBuffer& conn);
  void on_write_ready(int fd, ConnectionBuffer& conn);

  static std::unordered_map<std::string, std::string> mime_types();
  static std::string detect_mime(const std::string& path);
  bool serve_static(const std::string& uri, HttpResponse& res);
};
