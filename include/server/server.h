
#pragma once

#include <filesystem/StaticFileServer.h>
#include <string>

class ClientConnection;

class Server {
private:
    StaticFileServer staticFileServer;
    int serverSocket;
    std::string documentRoot;

    void handleClient(ClientConnection& client);

public:
    explicit Server(const std::string& root);

    ~Server();

    // Server owns its listening socket.
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    bool start(int port);
    void run();
};
