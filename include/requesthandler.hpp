#ifndef REQUESTHANDLER_HPP
#define REQUESTHANDLER_HPP

#include <string>
#include "document.hpp"
#include "schema.hpp"
#include "storage.hpp"

class RequestHandler{
private:
    Schema* schema;
    Storage* storage;
    std::string handleAgentBatch(JsonValue* root);
public:
    RequestHandler(Schema* schema, Storage* storage);
    std::string handleRequest(const std::string& request);
    std::string createResponse(bool success, const std::string& message, int count = 0, const JsonValue* data = nullptr);
};

#endif