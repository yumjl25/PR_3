#include "configparser.hpp"
#include "event.hpp"
#include "ringbuffer.hpp"
#include "jsonparser.hpp"
#include <iostream>
#include "sender.hpp"
#include "eventfilter.hpp"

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
    event.process = "test_app";
    event.rawLog = "Test event";

    Event result;
    if (!EventFilter::accepts(event, config)){
        cout << "Event filtered" << endl;
        return 0;
    }
    
    if (!buffer.push(event)){
        return 1;
    }

    Sender sender(config);

    if (!sender.sendBatch(buffer, error)){
        cerr << error << ", remaining: " << buffer.getSize() << endl;
        return 1;
    }

    cout << "Confirmed: 1, remaining: " << buffer.getSize() << endl;

    return 0;
}