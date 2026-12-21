#include "configparser.hpp"
#include <fstream>
#include <climits>

using namespace std;

static bool readNumber(const string& value, int& number){
    if (value.empty()) return false;

    number = 0;

    for (char c : value){
        if (c < '0' || c > '9') return false;

        int digit = c - '0';

        if (number > (INT_MAX - digit) / 10){
            return false;
        }

        number = number * 10 + digit;
    }
    return true;
}

static bool readText(string& value){
    if (value.empty()) return false;

    char first = value.front();

    if (first == '"' || first == '\''){

        if (value.size() < 3 || value.find(first, 1) != value.size() - 1){
            return false;
        }

        value = value.substr(1, value.size() - 2);

        return value.find_first_not_of(' ') != string::npos;
    }

    return value.find_first_of("[]{}|>&*!") == string::npos && value.find(": ") == string::npos;
}

static bool remember(Array& seen, const string& name){
    string old;

    for (int i = 0; i < seen.getSize(); i++){
        seen.get(i, old);

        if (name == old){
            return false;
        }
    }

    seen.push(name);
    return true;
}

static bool setValue(AgentConfig& cfg, const string& name, string value){
    if (name == "server.port"){
        return readNumber(value, cfg.port);
    }

    if (name == "logging.send_interval"){
        return readNumber(value, cfg.sendInterval);
    }

    if (name == "logging.batch_size"){
        return readNumber(value, cfg.batchSize);
    }

    if (name == "buffer.capacity"){
        return readNumber(value, cfg.bufferCapacity);
    }

    if (name == "network.reconnect_interval"){
        return readNumber(value, cfg.reconnectInterval);
    }

    if (!readText(value)) return false;

    if (name == "server.host"){
        cfg.host = value;
    }
    else if (name == "logging.agent_id"){
        cfg.agentId = value;
    }
    else{
        return false;
    }

    return true;
}

bool ConfigParser::loadFromFile(const string& path, AgentConfig& config, string& error){
    ifstream file(path);
    if (!file){
        error = "Cannot open " + path;
        return false;
    }

    AgentConfig tmp;
    Array seen;
    Array* list = nullptr;
    string line, section;
    int number = 0;

    auto fail = [&](const string& reason){
        error = path + ":" + to_string(number) + ": " + reason;
        return false;
    };

    while (getline(file, line)){
        number++;
        if (line.find('\t') != string::npos) return fail("Use spaces instead of tabs");
        char quote = 0;

        for (size_t i = 0; i < line.size(); i++){
            char c = line[i];
            if (quote){
                if (c == quote) quote = 0;
            }else if (c == '"' || c == '\''){
                quote = c;
            }else if (c == '#' && (i == 0 || line[i-1] == ' ')){
                line.resize(i);
                break;
            }
        }

        if (quote) return fail("Unclosed quote");
        size_t indent = line.find_first_not_of(" \r");

        if (indent == string::npos) continue;

        line.erase(line.find_last_not_of(" \r") + 1);
        line.erase(0, indent);

        if (indent == 4){
            if (!list || line.compare(0, 2, "- ") != 0) return fail("Unexpected list item");
            string item = line.substr(2);
            item.erase(0, item.find_first_not_of(' '));

            if (!readText(item)) return fail("Invalid list item");
            list->push(item);
            continue;
        }
        if (list && list->isEmpty()) return fail("Expected a list item");
        list = nullptr;

        if (indent == 0){
            if (line.back() != ':') return fail("Expected section:");
            section = line.substr(0, line.size()-1);

            if (section != "server" && section != "logging" && section != "buffer" &&
                section != "network" && section != "filters") return fail("Unknown section " + section);

            if (!remember(seen, section)) return fail("Duplicate section " + section);
            continue;
        }

        if (indent != 2 || section.empty()) return fail("Invalid indentation");
        size_t colon = line.find(':');

        if (colon == string::npos || (colon+1 < line.size() && line[colon+1] != ' '))
            return fail("Expected key: value");

        string name = section + "." + line.substr(0, colon);

        if (!remember(seen, name)) return fail("Duplicate key " + name);
        string value = line.substr(colon+1);
        value.erase(0, value.find_first_not_of(' '));

        if (name == "logging.sources") list = &tmp.sources;

        else if (name == "filters.exclude_processes") list = &tmp.excludeProcesses;

        else if (name == "filters.exclude_severity") list = &tmp.excludeSeverity;

        if (list){
            if (!value.empty()) return fail("Expected block list for " + name);
            
        }else if (!setValue(tmp, name, value)){
            return fail("Unknown key or invalid value for " + name);
        }
    }
    if (file.bad()) return fail("Read error");

    if (list && list->isEmpty()) return fail("Expected a list item");

    if (!tmp.validate(error)) return false;

    config.host.swap(tmp.host);
    config.agentId.swap(tmp.agentId);
    config.sources.swap(tmp.sources);
    config.excludeProcesses.swap(tmp.excludeProcesses);
    config.excludeSeverity.swap(tmp.excludeSeverity);
    config.port = tmp.port;
    config.sendInterval = tmp.sendInterval;
    config.batchSize = tmp.batchSize;
    config.bufferCapacity = tmp.bufferCapacity;
    config.reconnectInterval = tmp.reconnectInterval;
    return true;
}