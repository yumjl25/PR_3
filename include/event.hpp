#ifndef EVENT_HPP
#define EVENT_HPP

#include <string>
#include "document.hpp"

struct Event{
    std::string timestamp;
    std::string hostname;
    std::string source;
    std::string eventType;
    std::string severity;
    std::string user;
    std::string process;
    std::string command;
    std::string rawLog;

    JsonValue* toJson() const;
};

#endif