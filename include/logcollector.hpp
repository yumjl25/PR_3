#ifndef LOGCOLLECTOR_HPP
#define LOGCOLLECTOR_HPP

#include "agentconfig.hpp"

class LogCollector{
public:
    static int run(const AgentConfig& config, const std::string& directory, bool systemMode = false);
};

#endif