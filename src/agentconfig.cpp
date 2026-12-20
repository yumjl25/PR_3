#include "agentconfig.hpp"

using namespace std;

bool AgentConfig::validate(string& error) const {
    error.clear();

    if (host.empty()) error = "Missing server host";
    else if (port < 1 || port > 65535) error = "Invalid port";
    else if (agentId.empty()) error = "Missing agent_id";
    else if (sources.isEmpty()) error = "Missing log sources";
    else if (sendInterval <= 0) error = "Invalid send_interval";
    else if (batchSize < 1 || batchSize > 100) error = "Invalid batch_size";
    else if (bufferCapacity <= 0) error = "Invalid buffer capacity";
    else if (reconnectInterval <= 0) error = "Invalid reconnect_interval";

    if (!error.empty()) return false;

    for (int i = 0; i < sources.getSize(); i++){
        string source;
        sources.get(i, source);

        if (source != "auditd" && source != "syslog" && source != "auth" && source != "bash_history"){
            error = "Unknown source: " + source;
            return false;
        }
    }
    
    return true;
}