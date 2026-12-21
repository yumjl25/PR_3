#include "eventfilter.hpp"

using namespace std;

static bool contains(const Array& list, const string& value){
    string item;
    for (int i = 0; i < list.getSize(); i++){
        if (list.get(i, item) && item == value){
            return true;
        }
    }

    return false;
}

bool EventFilter::accepts(const Event& event, const AgentConfig& config){
    return !contains(config.excludeProcesses, event.process) && !contains(config.excludeSeverity, event.severity);
}