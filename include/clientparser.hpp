#ifndef CLIENTPARSER_HPP
#define CLIENTPARSER_HPP

#include <string>
#include "document.hpp"

class ClientParser{
private:
    std::string database;
    void skipSpaces(const std::string& command, size_t& pos);
    std::string readWord(const std::string& command, size_t& pos);
    JsonValue* readJson(const std::string& command, size_t& pos);
    bool parseFindOption(const std::string& command, size_t& pos, JsonValue& root, std::string& error);
public:
    explicit ClientParser(const std::string& database);
    bool parse(const std::string& command, std::string& request, std::string& error);
};

#endif