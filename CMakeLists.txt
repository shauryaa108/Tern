cmake_minimum_required(VERSION 3.16)
project(tern LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(TERN_BUILD_TESTS "Build unit tests" ON)
option(TERN_ASAN "AddressSanitizer + UBSan" OFF)
option(TERN_TSAN "ThreadSanitizer" OFF)

add_compile_options(-Wall -Wextra -Wpedantic)
if(TERN_ASAN)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=address,undefined)
endif()
if(TERN_TSAN)
  add_compile_options(-fsanitize=thread -g)
  add_link_options(-fsanitize=thread)
endif()

find_package(Threads REQUIRED)

add_library(tern_core STATIC
  src/net/socket.cpp
  src/http/parser.cpp
  src/http/response.cpp
  src/http/mime.cpp
  src/router.cpp
  src/static_files.cpp
  src/logger.cpp
  src/thread_pool.cpp
  src/server.cpp
)
target_include_directories(tern_core PUBLIC src)
target_link_libraries(tern_core PUBLIC Threads::Threads)

add_executable(tern src/main.cpp)
target_link_libraries(tern PRIVATE tern_core)

if(TERN_BUILD_TESTS)
  enable_testing()
  foreach(t parser_test router_test static_files_test thread_pool_test)
    add_executable(${t} tests/${t}.cpp)
    target_link_libraries(${t} PRIVATE tern_core)
    add_test(NAME ${t} COMMAND ${t})
  endforeach()
  add_test(NAME integration
           COMMAND ${CMAKE_SOURCE_DIR}/tests/integration.sh $<TARGET_FILE:tern>
           WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()
