#ifndef PROTOCOL_HPP
#define PROTOCOL_HPP
#include <string>
#include <cstddef>
#include <cstdint>

class Protocol{
private:
    static bool sendAll(int socket, const void* data, size_t size);
    static bool receiveAll(int socket, void* data, size_t size);
public:
    static bool sendMessage(int socket, const std::string& message);
    static bool receiveMessage(int socket, std::string& message);
    static bool setTimeout(int socket, int seconds);
};

#endif