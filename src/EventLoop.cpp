#include "EventLoop.h"

#include <cerrno>
#include <cstring>

#include "utils/Logger.h"

EventLoop::EventLoop() {
  kq_ = kqueue();
  if (kq_ == -1) {
    perror("kqueue");
    throw std::runtime_error("Failed to create kqueue");
  }
  update_kevent(static_cast<int>(user_event_ident_), EVFILT_USER, EV_ADD | EV_ENABLE);
}

EventLoop::~EventLoop() {
  if (kq_ != -1) close(kq_);
}

bool EventLoop::set_nonblocking(int fd) {
  int flags = fcntl(fd, F_GETFL, 0);
  if (flags == -1) return false;
  if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) return false;
  return true;
}

bool EventLoop::add_server_socket(int fd) {
  if (!set_nonblocking(fd)) return false;
  update_kevent(fd, EVFILT_READ, EV_ADD | EV_ENABLE);
  return true;
}

bool EventLoop::add_client_socket(int fd) {
  if (!set_nonblocking(fd)) return false;
  connections_.emplace(fd, ConnectionBuffer{});
  update_kevent(fd, EVFILT_READ, EV_ADD | EV_ENABLE);
  return true;
}

void EventLoop::remove_fd(int fd) {
  update_kevent(fd, EVFILT_READ, EV_DELETE);
  update_kevent(fd, EVFILT_WRITE, EV_DELETE);
  connections_.erase(fd);
  close(fd);
}

void EventLoop::update_kevent(int fd, int16_t filter, uint16_t flags, uint32_t fflags) {
  struct kevent ev;
  EV_SET(&ev, fd, filter, flags, fflags, 0, NULL);
  if (kevent(kq_, &ev, 1, NULL, 0, NULL) == -1) {
    utils::Logger::instance().error("kevent update failed: " + std::string(strerror(errno)));
  }
}

ConnectionBuffer* EventLoop::get_connection(int fd) {
  auto it = connections_.find(fd);
  if (it == connections_.end()) return nullptr;
  return &it->second;
}

void EventLoop::run() {
  running_ = true;
  std::vector<struct kevent> events(128);

  while (running_) {
    int nev = kevent(kq_, NULL, 0, events.data(), static_cast<int>(events.size()), NULL);
    if (nev == -1) {
      if (errno == EINTR) continue;
      utils::Logger::instance().error("kevent wait failed: " + std::string(strerror(errno)));
      break;
    }

    for (int i = 0; i < nev; ++i) {
      int fd = static_cast<int>(events[i].ident);
      int16_t filter = events[i].filter;
      uint16_t flags = events[i].flags;

      if (filter == EVFILT_USER && fd == static_cast<int>(user_event_ident_)) {
        std::queue<std::function<void()>> local;
        {
          std::lock_guard<std::mutex> lock(task_mutex_);
          std::swap(local, pending_);
        }
        while (!local.empty()) {
          auto fn = std::move(local.front());
          local.pop();
          try { fn(); } catch (...) {}
        }
        continue;
      }

      if (flags & EV_EOF) {
        // Peer closed
        remove_fd(fd);
        continue;
      }

      if (filter == EVFILT_READ) {
        if (on_read_) {
          auto* conn = get_connection(fd);
          if (conn) {
            on_read_(fd, *conn);
          } else {
            if (on_accept_) on_accept_(fd);
          }
        }
      } else if (filter == EVFILT_WRITE) {
        if (on_write_) {
          auto* conn = get_connection(fd);
          if (conn) {
            on_write_(fd, *conn);
          }
        }
      }
    }
  }
}

void EventLoop::stop() { running_ = false; }

void EventLoop::enable_write(int fd, bool enable) {
  update_kevent(fd, EVFILT_WRITE, enable ? (EV_ADD | EV_ENABLE) : EV_DELETE);
}

void EventLoop::post(std::function<void()> fn) {
  {
    std::lock_guard<std::mutex> lock(task_mutex_);
    pending_.push(std::move(fn));
  }
  wake();
}

void EventLoop::wake() {
  struct kevent ev;
  EV_SET(&ev, user_event_ident_, EVFILT_USER, 0, NOTE_TRIGGER, 0, NULL);
  kevent(kq_, &ev, 1, NULL, 0, NULL);
}
