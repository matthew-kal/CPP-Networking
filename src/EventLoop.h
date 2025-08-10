#pragma once

#include <sys/event.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include <queue>
#include <mutex>

#include "ThreadPool.h"

struct ConnectionBuffer {
  std::string read_buffer;
  std::string write_buffer;
  bool keep_alive{true};
  bool closed{false};
};

class EventLoop {
 public:
  using ReadCallback = std::function<void(int fd, ConnectionBuffer& state)>;
  using WriteCallback = std::function<void(int fd, ConnectionBuffer& state)>;
  using AcceptCallback = std::function<void(int fd)>;

  EventLoop();
  ~EventLoop();

  EventLoop(const EventLoop&) = delete;
  EventLoop& operator=(const EventLoop&) = delete;

  bool add_server_socket(int fd);
  bool add_client_socket(int fd);
  void remove_fd(int fd);
  void enable_write(int fd, bool enable);

  void set_read_callback(ReadCallback cb) { on_read_ = std::move(cb); }
  void set_write_callback(WriteCallback cb) { on_write_ = std::move(cb); }
  void set_accept_callback(AcceptCallback cb) { on_accept_ = std::move(cb); }

  void run();
  void stop();

  ConnectionBuffer* get_connection(int fd);
  void post(std::function<void()> fn);

 private:
  int kq_ = -1;
  uintptr_t user_event_ident_ = 1;  // EVFILT_USER identifier
  std::unordered_map<int, ConnectionBuffer> connections_;
  bool running_{false};

  ReadCallback on_read_{};
  WriteCallback on_write_{};
  AcceptCallback on_accept_{};

  std::mutex task_mutex_;
  std::queue<std::function<void()>> pending_;

  static bool set_nonblocking(int fd);
  void update_kevent(int fd, int16_t filter, uint16_t flags, uint32_t fflags = 0);
  void wake();
};
