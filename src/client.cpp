#include "client.hpp"
#include "protocol.hpp"

#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <netdb.h>

using namespace std;

Client::Client(const string& host, uint16_t port) : clientSocket(-1), host(host), port(port) {}

Client::~Client(){
    disconnect();
}

bool Client::connectToServer(){
    if (clientSocket != - 1){
        return true;
    }

    addrinfo hints{};

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* result = nullptr;

    string portString = to_string(port);

    if (getaddrinfo(host.c_str(), portString.c_str(), &hints, &result) != 0){
        cerr << "Failed to resolve host" << endl;
        return false;
    }

    for (addrinfo* current = result; current != nullptr; current = current->ai_next){
        clientSocket = socket(current->ai_family, current->ai_socktype, current->ai_protocol);
        if (clientSocket == -1) continue;

        if (connect(clientSocket, current->ai_addr, current->ai_addrlen) == 0){
            break;
        }

        close(clientSocket);
        clientSocket = -1;
    }

    freeaddrinfo(result);

    if (clientSocket == -1){
        cerr << "Connection failed" << endl;
        return false;
    }

    if (!Protocol::setTimeout(clientSocket, 60)){
        cerr << "Failed to set socket timeout" << endl;

        disconnect();

        return false;
    }

    cout << "Connected to server" << endl;
    return true;
}

void Client::disconnect(){
    if (clientSocket != -1){
        close(clientSocket);
        clientSocket = -1;
    }
}

bool Client::reconnect(){
    disconnect();
    return connectToServer();
}

bool Client::sendMessage(const string& message){
    if (clientSocket == -1){
        return false;
    }

    if (!Protocol::sendMessage(clientSocket, message)){
        disconnect();
        return false;
    }

    return true;
}

bool Client::receiveMessage(string& message){
    if (clientSocket == -1){
        return false;
    }

    if (!Protocol::receiveMessage(clientSocket, message)){
        disconnect();
        return false;
    }

    return true;
}