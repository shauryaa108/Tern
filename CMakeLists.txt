
cmake_minimum_required(VERSION 3.16)

project(HTTPServer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Server executable
add_executable(server
    src/main.cpp
    src/server/server.cpp
    src/server/ClientConnection.cpp

    src/http/HttpParser.cpp
    src/http/HttpRequest.cpp
    src/http/HttpResponse.cpp

    src/filesystem/StaticFileServer.cpp
)

target_include_directories(server PRIVATE include)

# Standalone testing client
add_executable(client
    tools/http_client.cpp
)

# Parser tests
add_executable(parser_test
    tests/parser_test.cpp
    src/http/HttpParser.cpp
    src/http/HttpRequest.cpp
)

target_include_directories(parser_test PRIVATE include)

enable_testing()
add_test(NAME ParserTests COMMAND parser_test)
