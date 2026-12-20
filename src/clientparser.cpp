#include "clientparser.hpp"
#include "jsonparser.hpp"
#include <cctype>

using namespace std;

ClientParser::ClientParser(const string& database) : database(database) {}

void ClientParser::skipSpaces(const string& command, size_t& pos){
    while (pos < command.size() && isspace(static_cast<unsigned char>(command[pos]))){
        pos++;
    }
}

string ClientParser::readWord(const string& command, size_t& pos){
    skipSpaces(command, pos);
    size_t start = pos;

    while (pos < command.size() && !isspace(static_cast<unsigned char>(command[pos]))){
        pos++;
    }

    return command.substr(start, pos - start);
}

JsonValue* ClientParser::readJson(const string& command, size_t& pos){
    skipSpaces(command, pos);

    if (pos >= command.size()) return nullptr;

    if (command[pos] != '{' && command[pos] != '['){
        return nullptr;
    }

    string json;
    int depth = 0;
    char quote = '\0';
    bool escaped = false;

    while (pos < command.size()){
        char c = command[pos++];

        if (quote != '\0'){
            if (escaped){
                if (quote == '\'' && c == '\''){
                    json += '\'';
                }
                else{
                    json += '\\';
                    json += c;
                }

                escaped = false;
            }
            else if (c == '\\'){
                escaped = true;
            }
            else if (c == quote){
                json += '"';
                quote = '\0';
            }
            else{
                if (c == '"'){
                    json += '\\';
                }

                json += c;
            }

            continue;
        }

        if (c == '"' || c == '\''){
            quote = c;
            json += '"';
        }
        else{
            json += c;

            if (c == '{' || c == '['){
                depth++;
            }
            else if (c == '}' || c == ']'){
                depth--;

                if (depth == 0){
                    return JsonParser::parse(json);
                }
            }
        }
    }

    return nullptr;
}

bool ClientParser::parse(const string& command, string& request, string& error){
    request.clear();
    error.clear();

    size_t pos = 0;

    string operation = readWord(command, pos);
    string collection = readWord(command, pos);

    for (size_t i = 0; i < operation.size(); i++){
        operation[i] = static_cast<char>(tolower(static_cast<unsigned char>(operation[i])));
    }

    if (operation != "insert" && operation != "find" && operation != "delete" && operation != "update"){
        error = "Unknown operation";
        return false;
    }

    if (collection.empty()){
        error = "Collection name required";
        return false;
    }

    JsonValue root;
    root.setObject();

    JsonValue* db = new JsonValue();
    db->setKey("database");
    db->setString(database);
    root.addChild(db);

    JsonValue* coll = new JsonValue();
    coll->setKey("collection");
    coll->setString(collection);
    root.addChild(coll);

    JsonValue* op = new JsonValue();
    op->setKey("operation");
    op->setString(operation);
    root.addChild(op);

    JsonValue* argument = readJson(command, pos);
    if (argument == nullptr){
        error = "Invalid JSON argument";
        return false;
    }

    if (operation == "insert"){
        if (argument->getType() == JSON_OBJECT){
            JsonValue* array = new JsonValue();
            array->setArray();
            array->addChild(argument);

            argument = array;
        }else if (argument->getType() != JSON_ARRAY){
            delete argument;
            error = "Invalid insert data";
            return false;
        }

        argument->setKey("data");
        root.addChild(argument);
    }else{
        if (argument->getType() != JSON_OBJECT){
            delete argument;
            error = "Invalid query";
            return false;
        }

        argument->setKey("query");
        root.addChild(argument);

        if (operation == "update"){
            JsonValue* update = readJson(command, pos);
            if (update == nullptr || update->getType() != JSON_OBJECT){
                delete update;
                error = "Invalid update";
                return false;
            }
            update->setKey("update");
            root.addChild(update);
        }
        if (operation == "find"){
            if (!parseFindOption(command, pos, root, error)){
                return false;
            }
        }
    }

    skipSpaces(command, pos);

    if (pos != command.size()){
        error = "Unexpected arguments";
        return false;
    }
    request = JsonParser::stringify(&root);

    return true;
}

bool ClientParser::parseFindOption(const string& command, size_t& pos, JsonValue& root, string& error){
    skipSpaces(command, pos);

    if (pos == command.size()) return true;

    JsonValue* projection = readJson(command, pos);

    if (projection == nullptr || projection->getType() != JSON_OBJECT){
        delete projection;
        error = "Invalid projection";
        return false;
    }

    projection->setKey("projection");
    root.addChild(projection);

    skipSpaces(command, pos);

    if (pos == command.size()) return true;

    JsonValue* sort = readJson(command, pos);

    if (sort == nullptr || sort->getType() != JSON_OBJECT){
        delete sort;
        error = "Invalid sort";
        return false;
    }

    sort->setKey("sort");
    root.addChild(sort);

    skipSpaces(command, pos);
    if (pos == command.size()) return true;

    string limitString = readWord(command, pos);
    JsonValue* limit = JsonParser::parse(limitString);

    if (limit == nullptr || limit->getType() != JSON_INT || limit->getValue()[0] == '-'){
        delete limit;
        error = "Invalid limit";
        return false;
    }

    limit->setKey("limit");
    root.addChild(limit);

    return true;
}