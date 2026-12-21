#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>
#include <cstdint>
#include <iostream>

class Client{
private:
    int clientSocket;
    std::string host;
    uint16_t port;
public:
    Client(const std::string& host, uint16_t port);
    ~Client();

    bool connectToServer();
    void disconnect();
    bool reconnect();

    bool sendMessage(const std::string& mesage);
    bool receiveMessage(std::string& message);

    Client(const Client&) = delete;
    Client& operator=(const Client&) =  delete;
};

#endif