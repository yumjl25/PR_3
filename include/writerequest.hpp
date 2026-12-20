#ifndef WRITEREQUEST_HPP
#define WRITEREQUEST_HPP

#include <string>
#include <mutex>
#include <condition_variable>

struct WriteRequest{
    std::string request;
    std::string response;

    bool completed;

    std::mutex mutex;
    std::condition_variable condition;

    explicit WriteRequest(const std::string& request) : request(request), completed(false) {}
};

#endif