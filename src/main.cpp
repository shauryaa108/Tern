#include "server/server.h"

#include<string>

using namespace std;

int main(int argc, char* argv[]) {

    std::string documentRoot = "./public";
    if(argc >= 3 && std::string(argv[1]) == "--root"){
        documentRoot = argv[2];
    }
    Server server(documentRoot);

    if (!server.start(4221))
        return 1;

    server.run();

    return 0;
}