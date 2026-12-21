#include "configparser.hpp"
#include "event.hpp"
#include "ringbuffer.hpp"
#include "jsonparser.hpp"
#include <iostream>

using namespace std;

int main(int argc, char* argv[]){
    if (argc > 2){
        cerr << "Usage: ./siem_agent [config.yaml]" << endl;
        return 1;
    }

    string path = argc == 2 ? argv[1] : "config/agent.yaml";

    AgentConfig config;
    string error;

    if (!ConfigParser::loadFromFile(path, config, error)){
        cerr << error << endl;
        return 1;
    }

    cerr << "Test mode: " << config.agentId << ", sources: " << config.sources.getSize() << endl;

    RingBuffer<Event> buffer(config.bufferCapacity);

    Event event;

    event.timestamp = "2026-01-15T10:30:00Z";
    event.hostname = "ubuntu-test";
    event.source = "syslog";
    event.eventType = "agent_test";
    event.severity = "low";
    event.process = "siem_agent";
    event.rawLog = "Test event";

    Event result;

    if (!buffer.push(event) || !buffer.pop(result)){
        cerr << "Buffer test failed" << endl;
        return 1;
    }

    JsonValue* json = result.toJson();

    cout << JsonParser::stringify(json) << endl;

    delete json;

    return 0;
}