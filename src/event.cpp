#include "event.hpp"

using namespace std;

static void addField(JsonValue* object, const string& key, const string& value){
    JsonValue* field = new JsonValue(value);
    field->setKey(key);
    object->addChild(field);
}

JsonValue* Event::toJson() const {
    JsonValue* object = new JsonValue();
    object->setObject();

    addField(object, "timestamp", timestamp);
    addField(object, "hostname", hostname);
    addField(object, "source", source);
    addField(object, "event_type", eventType);
    addField(object, "severity", severity);
    addField(object, "user", user);
    addField(object, "process", process);
    addField(object, "command", command);
    addField(object, "raw_log", rawLog);

    return object;
}