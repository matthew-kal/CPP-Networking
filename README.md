# C++ HTTP/1.1 Server (macOS, kqueue, C++17)

A modern, production-style HTTP/1.1 server implemented in C++17 for macOS. It uses non-blocking sockets and kqueue in a single-threaded event loop for all I/O, and a worker thread pool to process requests once fully parsed. The design cleanly separates I/O orchestration from application logic, optimizing responsiveness and throughput.

## Features
- Non-blocking TCP server using kqueue on macOS
- Single-threaded event loop for all accept/read/write operations
- Worker thread pool for CPU-bound request handling
- HTTP/1.1 compliant request parsing (GET, POST, headers, Content-Length bodies)
- Keep-Alive (persistent connections) under HTTP/1.1
- Router for mapping method/path to handlers
- Static file server with MIME type detection from `public/`
- Structured, thread-safe logging
- Clean CMake build (core library, server executable, test target)
- Unit tests via GoogleTest (parser and router)

## Architecture Overview
The server follows an evented I/O model with explicit separation of concerns.

- Event Loop (I/O thread)
  - Runs a single `kqueue` wait loop and processes readiness notifications.
  - Accepts new connections and configures them non-blocking.
  - Reads bytes into per-connection buffers.
  - Incrementally feeds the HTTP parser until a complete request is formed.
  - Writes response bytes when sockets become writable.
  - Manages write-interest (enable/disable EVFILT_WRITE) depending on output buffers.

- Worker Thread Pool (N workers)
  - Receives fully parsed `HttpRequest` instances.
  - Executes route handlers or static file serving.
  - Builds an `HttpResponse`, serializes to wire format.
  - Posts a small task back to the event loop thread to append the serialized response to the connection’s write buffer and enable EVFILT_WRITE.

- Cross-thread Posting
  - The event loop registers an `EVFILT_USER` event as a wake-up mechanism.
  - Worker threads enqueue tasks to a thread-safe queue and trigger the user event to wake the loop, ensuring all socket state changes happen on the I/O thread.

### Connection Lifecycle
1. Listen socket signals readable → `accept()` loop accepts all available connections.
2. Client socket signals readable → read into `read_buffer`.
3. Incremental parse:
   - If incomplete → await more data.
   - If error → prepare 400 response and close.
   - If complete → dispatch request to the thread pool.
4. Worker handles routing/static, builds `HttpResponse`, serializes, posts back.
5. Event loop appends to `write_buffer`, enables EVFILT_WRITE.
6. On writable, drain `write_buffer` to the socket.
7. If response finished and keep-alive is true → disable write interest and continue.
8. If not keep-alive or error → close connection and remove from kqueue.

## HTTP Handling
- Request Parser
  - Validates request line and HTTP version (HTTP/1.1 required).
  - Parses headers including `Host`, `Content-Length`, `Connection`.
  - Supports bodies framed by `Content-Length`.
  - Incremental: can handle partial arrivals and pipelined requests (processed sequentially).

- Keep-Alive
  - HTTP/1.1 defaults to keep-alive; respects `Connection: close` to close after response.
  - Responses include `Connection: keep-alive` or `close`, and always a `Content-Length`.

- Static Files
  - Served from `public/` (relative to the working directory) with safe MIME detection by extension.
  - `/` maps to `public/index.html`.

- Routing
  - Register GET/POST handlers programmatically.
  - If no route matches, static serving is attempted; otherwise `404 Not Found`.

## Project Layout
```
CPP-Networking/
├─ CMakeLists.txt
├─ src/
│  ├─ CMakeLists.txt
│  ├─ main.cpp
│  ├─ Server.{h,cpp}
│  ├─ EventLoop.{h,cpp}
│  ├─ ThreadPool.{h,cpp}
│  ├─ http/
│  │  ├─ HttpParser.{h,cpp}
│  │  ├─ HttpRequest.{h,cpp}
│  │  ├─ HttpResponse.{h,cpp}
│  │  └─ Router.{h,cpp}
│  └─ utils/
│     └─ Logger.{h,cpp}
├─ tests/
│  ├─ CMakeLists.txt
│  ├─ test_http_parser.cpp
│  └─ test_router.cpp
└─ public/
   └─ index.html
```

## Build and Run (macOS)
Prerequisites: CMake 3.16+, Apple Clang (Xcode Command Line Tools), internet access (to fetch GoogleTest).

- Configure
```
cmake -S /Users/you/CPP-Networking -B /Users/you/CPP-Networking/build -DCMAKE_BUILD_TYPE=Release
```
- Build
```
cmake --build /Users/you/CPP-Networking/build -j
```
- Run unit tests
```
/Users/you/CPP-Networking/build/bin/unit_tests
```
- Run server (default port 8080, or pass a port argument)
```
/Users/you/CPP-Networking/build/bin/http_server 8080
```

## Usage Examples
- Static index
```
curl -i http://127.0.0.1:8080/
```
- JSON route
```
curl -i http://127.0.0.1:8080/api/data
```
- POST body
```
curl -i -X POST http://127.0.0.1:8080/submit -d 'payload'
```

## Configuration
- Port: positional argument to the `http_server` executable (default 8080).
- Static directory: defaults to `public/`. Can be changed programmatically via `Server::set_static_dir()`.
- Worker threads: by default `std::thread::hardware_concurrency()`. You can override by constructing `Server(port, workers)`.
- Logging: default level INFO; can be adjusted by `Logger::instance().set_level(...)` in code.

## Error Handling and Logging
- All syscalls are checked; on fatal I/O errors the connection is closed and removed from kqueue.
- Logging includes timestamps and levels (DEBUG/INFO/WARN/ERROR). Errors print to stderr.
- Known benign log: when disabling an event that wasn’t previously added, `kevent` may return `ENOENT`. This can be ignored or handled explicitly if you prefer quieter logs.

## Performance Characteristics
- Event loop never blocks on per-connection locks; only one thread touches sockets and connection state.
- Worker pool absorbs CPU-bound work (routing, serialization, file I/O). For very large file serving, consider using `sendfile` or zero-copy techniques.
- Incremental parsing minimizes copy/parse overhead on partial reads and supports pipelined requests serially.

## Security Considerations
- Static serving is limited to files under `public/`; ensure URIs are normalized to prevent path traversal before expanding features.
- Recommended production hardening:
  - Maximum header and body size limits.
  - Read and idle timeouts.
  - Validation of `Host` if you implement virtual hosting.
  - Optional TLS termination (not included).
  - CORS configuration for API routes if accessed cross-origin.

## Testing
- GoogleTest test suite validates:
  - HTTP parser correctness for GET, POST with `Content-Length`, and incomplete request detection.
  - Router path/method dispatch and not-found behavior.
- Extend tests to cover error cases, large bodies, multiple pipelined requests, and keep-alive reuse.

## macOS/kqueue Notes
- Readiness notifications:
  - `EVFILT_READ` for accept/read.
  - `EVFILT_WRITE` enabled when there is pending output and disabled once drained.
  - `EVFILT_USER` as a cross-thread wake-up to serialize state updates in the I/O thread.
- All sockets are marked non-blocking (`O_NONBLOCK`).

## Limitations (Deliberate)
- No chunked transfer-encoding yet (neither request nor response). Bodies must have `Content-Length`.
- No HTTP/2 or TLS termination.
- Router is path-exact; no path parameters or wildcards.
- MIME detection is by extension only.

## Roadmap / Future Work
- Chunked transfer-encoding for streaming.
- Request timeouts, keep-alive idle timeouts, and max header/body limits.
- Route patterns with parameters and middleware support.
- Static file caching, conditional requests, ETags, Range requests.
- Directory traversal protection and URI normalization.
- Access logs and structured JSON logging.
- Graceful shutdown on signals and draining in-flight requests.
- TLS support and HTTP/2 (via ALPN) behind a TLS terminator.

## License
This repository does not include a license by default. Add one if you intend to distribute.
