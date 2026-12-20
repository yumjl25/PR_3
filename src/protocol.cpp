#include "protocol.hpp"

#include <sys/socket.h>
#include <arpa/inet.h>
#include <cerrno>
#include <sys/time.h>

using namespace std;

bool Protocol::sendAll(int socket, const void* data, size_t size){
    const char* buffer = static_cast<const char*>(data);
    
    size_t totalSent = 0;

    while(totalSent < size){
        ssize_t sent = send(socket, buffer + totalSent, size - totalSent, MSG_NOSIGNAL);
        if (sent < 0 && errno == EINTR){
            continue;
        }

        if (sent <= 0){
            return false;
        }

        totalSent += sent;
    }
    return true;
}

bool Protocol::receiveAll(int socket, void* data, size_t size){
    char* buffer = static_cast<char*>(data);

    size_t totalReceived = 0;

    while (totalReceived < size){
        ssize_t received = recv(socket, buffer + totalReceived, size - totalReceived, 0);
        if (received < 0 && errno == EINTR){
            continue;
        }

        if (received <= 0){
            return false;
        }

        totalReceived += received;
    }
    return true;
}

static constexpr uint32_t MAX_MESSAGE_SIZE = 16 * 1024 * 1024;

bool Protocol::sendMessage(int socket, const string& message){
    if (message.empty() || message.size() > MAX_MESSAGE_SIZE){
        return false;
    }

    uint32_t size = htonl(static_cast<uint32_t>(message.size()));

    if (!sendAll(socket, &size, sizeof(size))){
        return false;
    }

    return sendAll(socket, message.data(), message.size());
}

bool Protocol::receiveMessage(int socket, string& message){
    message.clear();
    uint32_t size = 0;

    if (!receiveAll(socket, &size, sizeof(size))){
        return false;
    }

    size = ntohl(size);
    
    if (size == 0 || size > MAX_MESSAGE_SIZE){
        return false;
    }

    message.resize(size);

    if (!receiveAll(socket, message.data(), size)){
        message.clear();
        return false;
    }

    return true;

}

bool Protocol::setTimeout(int socket, int seconds){
    timeval timeout{};

    timeout.tv_sec = seconds;
    timeout.tv_usec = 0;

    if (setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO,&timeout, sizeof(timeout)) == -1){
        return false;
    }

    if (setsockopt(socket, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == -1){
        return false;
    }

    return true;
}
