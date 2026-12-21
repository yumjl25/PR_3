#include "requesthandler.hpp"
#include "jsonparser.hpp"
#include "list.hpp"


using namespace std;

RequestHandler::RequestHandler(Schema* schema, Storage* storage) : schema(schema), storage(storage) {}

string RequestHandler::createResponse(bool success, const string& message, int count, const JsonValue* data){
    JsonValue response;
    response.setObject();

    JsonValue* status = new JsonValue();
    status->setKey("status");
    status->setString(success ? "success" : "error");
    response.addChild(status);

    JsonValue* msg = new JsonValue();
    msg->setKey("message");
    msg->setString(message);
    response.addChild(msg);

    JsonValue* result = new JsonValue();
    result->setArray();

    if (data != nullptr){
        if (!result->copyFrom(data)){
            delete result;
            return "";
        }
    }

    result->setKey("data");
    response.addChild(result);

    JsonValue* counter = new JsonValue();
    counter->setKey("count");
    counter->setInt(count);
    response.addChild(counter);

    return JsonParser::stringify(&response);
}

string RequestHandler::handleRequest(const string& request){
    JsonValue* root = JsonParser::parse(request);
    if (root == nullptr){
        return createResponse(false, "Invalid JSON");
    }

    if (root->getType() != JSON_OBJECT){
        delete root;
        return createResponse(false, "Request must be an object");
    }

    if (root->find("events") && !root->find("operation")){
        string response = handleAgentBatch(root);

        delete root;
        return response;
    }

    JsonValue* database = root->find("database");
    JsonValue* collection = root->find("collection");
    JsonValue* operation = root->find("operation");

    if (database == nullptr || database->getType() != JSON_STRING || database->getValue().empty()){
        delete root;
        return createResponse(false, "Invalid database");
    }

    if (collection == nullptr || collection->getType() != JSON_STRING || collection->getValue().empty()){
        delete root;
        return createResponse(false, "Invalid collection");
    }

    if (operation == nullptr || operation->getType() != JSON_STRING || operation->getValue().empty()){
        delete root;
        return createResponse(false, "Invalid operation");
    }

    if (database->getValue() != schema->getName()){
        delete root;
        return createResponse(false, "Database not found");
    }

    if (schema->findCollection(collection->getValue()) == nullptr){
        delete root;
        return createResponse(false, "Collection not found");
    }

    string op = operation->getValue();
    string collectionName = collection->getValue();
    string response;

    if (op == "insert"){
        JsonValue* data = root->find("data");

        if (data == nullptr || data->getType() != JSON_ARRAY){
            response = createResponse(false, "Invalid insert data");
        }
        else{
            int expectedCount = 0;
            JsonValue* current = data->getChild();

            while (current != nullptr){
                expectedCount++;
                current = current->getNext();
            }

            int inserted = storage->insertMany(collectionName, data);

            if (inserted < 0){
                response = createResponse(false, "Insert failed");
            }
            else if (inserted != expectedCount){
                response = createResponse(false, "Incomplete insert", inserted);
            }
            else{
                response = createResponse(true, "Documents inserted", inserted);
            }
        }

    }else if (op == "delete"){
        JsonValue* query = root->find("query");
        if (query == nullptr || query->getType() != JSON_OBJECT){
            response = createResponse(false, "Invalid query");
        }else{
            int deleted = storage->deleteMany(collectionName, query);

            if (deleted < 0){
                response = createResponse(false, "Delete failed");
            }else{
                response = createResponse(true, "Documents deleted", deleted);
            }
        }
    }else if (op == "update"){
        JsonValue* query = root->find("query");
        JsonValue* update = root->find("update");

        if (query == nullptr || query->getType() != JSON_OBJECT){
            response = createResponse(false, "Invalid query");
        }else if (update == nullptr || update->getType() != JSON_OBJECT){
            response = createResponse(false, "Invalid update");
        }
        else{
            int updated = storage->updateMany(collectionName, query, update);

            if (updated < 0){
                response = createResponse(false, "Update failed");
            }else{
                response = createResponse(true, "Documents updated", updated);
            }
        }
    }else if (op == "find"){
        JsonValue* query = root->find("query");
        JsonValue* limitValue = root->find("limit");
        JsonValue* projectionValue = root->find("projection");
        JsonValue* sortValue = root->find("sort");

        int limit = 0;
        List projection;
        string sortField;
        bool ascending = true;
        string error;

        if (query == nullptr || query->getType() != JSON_OBJECT){
            error = "Invalid query";
        }

        if (error.empty() && limitValue != nullptr){
            if (limitValue->getType() != JSON_INT){
                error = "Invalid limit";
            }else{
                limit = stoi(limitValue->getValue());
                if (limit < 0){
                    error = "Invalid value";
                }
            }
        }

        if (error.empty() && projectionValue != nullptr){
            if (projectionValue->getType() != JSON_OBJECT){
                error = "Invalid projection";
            }else{
                JsonValue* current = projectionValue->getChild();
                while (current != nullptr){
                    if (current->getType() != JSON_INT || current->getValue() != "1"){
                        error = "Invalid projection field";
                        break;
                    }

                    projection.pushTail(current->getKey());
                    current = current->getNext();
                }
            }
        }

        if (error.empty() && sortValue != nullptr){
            if (sortValue->getType() != JSON_OBJECT){
                error = "Invalid sort";
            }
            else{
                JsonValue* field = sortValue->getChild();

                if (field == nullptr || field->getNext() != nullptr || field->getType() != JSON_INT || (field->getValue() != "1" && field->getValue() != "-1")){
                    error = "Invalid sort field";
                }
                else{
                    sortField = field->getKey();
                    ascending = field->getValue() == "1";
                }
            }
        }

        if (!error.empty()){
            response = createResponse(false, error);
        }else{
            JsonValue result;
            result.setArray();
            int found = storage->find(collectionName, query, limit, projectionValue != nullptr ? &projection : nullptr, sortField, ascending, &result);
            if (found < 0){
                response = createResponse(false, "Find failed");
            }else{
                response = createResponse(true, "Documents found", found, &result);
            }
        }
    }else{
        response = createResponse(false, "Unknown operation");
    }

    delete root;
    return response;
}

string RequestHandler::handleAgentBatch(JsonValue* root){
    JsonValue* agent = root->find("agent_id");
    JsonValue* time = root->find("timestamp");
    JsonValue* events = root->find("events");

    if (!agent || agent->getType() != JSON_STRING || agent->getValue().empty()){
        return createResponse(false, "Invalid agent_id");
    }

    if (!time || time->getType() != JSON_STRING || time->getValue().empty()){
        return createResponse(false, "Invalid batch timestamp");
    }

    if (!events || events->getType() != JSON_ARRAY || !events->getChild()){
        return createResponse(false, "Expected non-empty events array");
    }

    const char* fields[] = {"timestamp", "hostname", "source", "event_type", "severity", "user", "process", "command", "raw_log"};
    int count = 0;

    for (JsonValue* event = events->getChild(); event; event = event->getNext()){
        if (++count > 100){
            return createResponse(false, "Batch too large");
        }

        if (event->getType() != JSON_OBJECT || event->find("agent_id")){
            createResponse(false, "Invalid event " + to_string(count));
        }

        for (const char* name : fields){
            JsonValue* field = event->find(name);
            if (!field || field->getType() != JSON_STRING){
                return createResponse(false, "Invalid event " + to_string(count) + ": " + name);
            }
        }

        int total = 0;

        for (JsonValue* field = event->getChild(); field; field = field->getNext()){
            total++;
        }

        if (total != 9 || event->find("timestamp")->getValue().empty()){
            return createResponse(false, "Invalid event " + to_string(count));
        }

        JsonValue* id = new JsonValue(agent->getValue());
        id->setKey("agent_id");
        event->addChild(id);
    }

    int inserted = storage->insertMany("security_events", events);

    if (inserted < 0){
        return createResponse(false, "Insert failed");
    }

    if (inserted != count){
        return createResponse(false, "Incomplete insert", inserted);
    }

    return createResponse(true, "Events inserted", inserted);
}