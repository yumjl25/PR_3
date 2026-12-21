#ifndef CONFIGPARSER_HPP
#define CONFIGPARSER_HPP

#include <string>
#include "agentconfig.hpp"

class ConfigParser{
public:
    static bool loadFromFile(const std::string& path, AgentConfig& config, std::string& error);
};

#endif