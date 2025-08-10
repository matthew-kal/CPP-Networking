
set(CORE_SOURCES
  Server.cpp
  EventLoop.cpp
  ThreadPool.cpp
  http/HttpParser.cpp
  http/HttpRequest.cpp
  http/HttpResponse.cpp
  http/Router.cpp
  utils/Logger.cpp
)

set(CORE_HEADERS
  Server.h
  EventLoop.h
  ThreadPool.h
  http/HttpParser.h
  http/HttpRequest.h
  http/HttpResponse.h
  http/Router.h
  utils/Logger.h
)

add_library(server_core ${CORE_SOURCES} ${CORE_HEADERS})

add_executable(http_server main.cpp)
target_link_libraries(http_server PRIVATE server_core)

if(APPLE)
endif()

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|AppleClang|GNU")
  target_compile_options(server_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
  target_compile_options(http_server PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

target_include_directories(server_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(http_server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

install(TARGETS http_server RUNTIME DESTINATION bin)
