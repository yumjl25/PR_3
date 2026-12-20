#include "client.hpp"
#include "clientparser.hpp"
#include "clientconfig.hpp"
#include <iostream>
#include <string>

using namespace std;

int executeCommand(Client& client, ClientParser& parser, const string& command){
    string request;
    string response;
    string error;

    if (!parser.parse(command, request, error)){
        cerr << error << endl;
        return 1;
    }

    if (!client.sendMessage(request)){
        cerr << "Send failed" << endl;
        return 2;
    }

    if (!client.receiveMessage(response)){
        cerr << "Receive failed" << endl;
        return 2;
    }

    cout << response << endl;

    return 0;
}

int main(int argc, char* argv[]){
    ClientConfig config;
    string error;

    if (!parseClientArgs(argc, argv, config, error)){
        cerr << error << endl;
        return 1;
    }

    Client client(config.host, config.port);
    ClientParser parser(config.database);

    if (!client.connectToServer()){
        return 1;
    }

    if (!config.query.empty()){
        return executeCommand(client, parser, config.query);
    }

    string command;

    while (true){
        cout << "db> ";

        if (!getline(cin, command)){
            break;
        }

        if (command == "exit"){
            break;
        }

        if (command.empty()){
            continue;
        }

        if (executeCommand(client, parser, command) == 2){
            return 2;
        }
    }

    return 0;
}