#include "server.hpp"
#include "schema.hpp"
#include "storage.hpp"
#include "daemon.hpp"
#include <cstring>
#include <iostream>

using namespace std;

int main(int argc, char* argv[]) {
    bool daemonMode = false;
    if (argc == 2 && string(argv[1]) == "--daemon"){
        daemonMode = true;
    }
    else if (argc != 1){
        cerr << "Usage: ./db_server [--daemon]" << endl;
        return 1;
    }

    if (daemonMode && !daemonize()){
        cerr << "Daemonization failed" << endl;
        return 1;
    }
    
    Schema schema;
    if (!schema.loadFromFile("schema.json")){
        cerr << "Schema loading error" << endl;
        return 1;
    }

    schema.createDirectories();

    Storage storage(&schema);

    Server server(8080, &schema, &storage);

    if (!server.start()){
        return 1;
    }

    server.run();

    return 0;
}