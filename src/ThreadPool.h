#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

class ThreadPool {
 public:
  explicit ThreadPool(std::size_t worker_count = std::thread::hardware_concurrency());
  ~ThreadPool();

  ThreadPool(const ThreadPool&) = delete;
  ThreadPool& operator=(const ThreadPool&) = delete;

  template <typename Func, typename... Args>
  auto enqueue(Func&& f, Args&&... args) -> std::future<decltype(f(args...))>;

  void stop();

 private:
  std::vector<std::thread> workers_;
  std::queue<std::function<void()>> tasks_;
  std::mutex mutex_;
  std::condition_variable cv_;
  std::atomic<bool> stopping_{false};

  void worker_loop();
};

template <typename Func, typename... Args>
auto ThreadPool::enqueue(Func&& f, Args&&... args) -> std::future<decltype(f(args...))> {
  using ReturnT = decltype(f(args...));
  auto packaged = std::make_shared<std::packaged_task<ReturnT()>>(
      std::bind(std::forward<Func>(f), std::forward<Args>(args)...));
  std::future<ReturnT> fut = packaged->get_future();
  {
    std::lock_guard<std::mutex> lock(mutex_);
    tasks_.emplace([packaged]() { (*packaged)(); });
  }
  cv_.notify_one();
  return fut;
}
