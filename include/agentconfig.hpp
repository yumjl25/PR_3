#ifndef AGENTCONFIG_HPP
#define AGENTCONFIG_HPP

#include "array.hpp"
#include <string>

struct AgentConfig{
    std::string host = "127.0.0.1";
    int port = 8080;
    std::string agentId;
    Array sources;

    int sendInterval = 30;
    int batchSize = 100;
    int bufferCapacity = 1000;
    int reconnectInterval = 5;

    Array excludeProcesses;
    Array excludeSeverity;

    bool validate(std::string& error) const;
};

#endif