#ifndef LOGPARSER_HPP
#define LOGPARSER_HPP

#include "event.hpp"
#include <ctime>

class LogParser{
private:
    std::string host;
    static bool systemLine(const std::string& line, Event& event);
    static bool auditLine(const std::string& line, Event& event);

public:
    LogParser();

    bool parse(const std::string& source, const std::string& line, Event& event, time_t history_time = 0) const;
};

#endif