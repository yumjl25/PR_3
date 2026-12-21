#include "sender.hpp"
#include "jsonparser.hpp"

#include <thread>
#include <memory>
#include <ctime>
#include <chrono>

using namespace std;

Sender::Sender(const AgentConfig& config) : client(config.host, config.port), agentId(config.agentId), batchSize(config.batchSize), reconnectInterval(config.reconnectInterval) {}

string Sender::buildPacket(const RingBuffer<Event>& buffer, int count) const {
    time_t now = time(nullptr);

    tm utc{};

    char timestamp[21];

    if (!gmtime_r(&now, &utc) ||
        !strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &utc)){
        return "";
    }

    JsonValue packet;
    packet.setObject();

    JsonValue* id = new JsonValue(agentId);
    packet.addChild(id);
    id->setKey("agent_id");

    JsonValue* sentAt = new JsonValue(string(timestamp));
    packet.addChild(sentAt);
    sentAt->setKey("timestamp");

    JsonValue* events = new JsonValue();
    packet.addChild(events);
    events->setKey("events");
    events->setArray();

    Event event;

    for (int i = 0; i < count; i++){
        if (!buffer.peek(i, event)){
            return "";
        }

        events->addChild(event.toJson());
    }
    return JsonParser::stringify(&packet);
}

bool Sender::checkResponse(const string& response, int count, string& error) const {
    unique_ptr<JsonValue> root(JsonParser::parse(response));

    if (!root || root->getType() != JSON_OBJECT){
        error = "Invalid server response";
        return false;
    }

    JsonValue* status = root->find("status");
    JsonValue* inserted = root->find("count");

    if (!status || status->getType() != JSON_STRING || status->getValue() != "success"){
        JsonValue* message = root->find("message");

        error = message ? message->getValue() : "Batch rejected";
        return false;
    }

    if (!inserted || inserted->getType() != JSON_INT || inserted->getValue() != to_string(count)){
        error = "Unexpected inserted count";
        return false;
    }

    return true;
}

bool Sender::sendBatch(RingBuffer<Event>& buffer, string& error){
    error.clear();

    if (buffer.isEmpty()) return true;

    int count = buffer.getSize();

    if (count > batchSize){
        count = batchSize;
    }

    string packet = buildPacket(buffer, count);

    if (packet.empty()){
        error = "Cannot build packet";
        return false;
    }

    if (!client.connectToServer()){
        this_thread::sleep_for(chrono::seconds(reconnectInterval));

        if (!client.reconnect()){
            error = "Server unavailable";
            return false;
        }
    }

    string response;
    if (!client.sendMessage(packet) || !client.receiveMessage(response)){
        error = "Delivery unconfirmed";
        return false;
    }

    if (!checkResponse(response, count, error)){
        return false;
    }

    Event removed;
    for (int i = 0; i < count; i++){
        buffer.pop(removed);
    }
    return true;
}