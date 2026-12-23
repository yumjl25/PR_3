#include "configparser.hpp"
#include "event.hpp"
#include "ringbuffer.hpp"
#include "jsonparser.hpp"
#include <iostream>
#include "sender.hpp"
#include "eventfilter.hpp"
#include "logcollector.hpp"

using namespace std;

int main(int argc, char* argv[]){
    bool watch = argc >= 2 &&
                 string(argv[1]) == "--watch";

    bool systemMode = argc >= 2 &&
                      string(argv[1]) == "--system";

    if ((watch && (argc < 3 || argc > 4)) ||
        (systemMode && argc > 3) ||
        (!watch && !systemMode && argc > 2)){

        cerr << "Usage:" << endl;
        cerr << "./siem_agent [config.yaml]" << endl;
        cerr << "./siem_agent --watch DIRECTORY [config.yaml]" << endl;
        cerr << "./siem_agent --system [config.yaml]" << endl;

        return 1;
    }

    string path = "config/agent.yaml";

    if (watch && argc == 4){
        path = argv[3];
    }
    else if (systemMode && argc == 3){
        path = argv[2];
    }
    else if (!watch && !systemMode && argc == 2){
        path = argv[1];
    }

    AgentConfig config;
    string error;

    if (!ConfigParser::loadFromFile(path, config, error)){
        cerr << error << endl;
        return 1;
    }

    if (watch){
        return LogCollector::run(config, argv[2]);
    }
    if (systemMode){
        return LogCollector::run(config, "", true);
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