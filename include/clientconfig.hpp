#ifndef CLIENTCONFIG_HPP
#define CLIENTCONFIG_HPP

#include <string>
#include <cstdint>

struct ClientConfig{
    std::string host = "localhost";
    uint16_t port = 8080;
    std::string database;
    std::string query;
};

bool parseClientArgs(int args, char* argv[], ClientConfig& config, std::string& error);

#endif