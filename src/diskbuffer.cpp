#include "diskbuffer.hpp"
#include "jsonparser.hpp"

#include <memory>
#include <fstream>
#include <cstdio>

using namespace std;

bool DiskBuffer::save(const string& path, const FilePosition& next, const RingBuffer<Event>& buffer){
    if (buffer.isEmpty() || buffer.getSize() > 100){
        return false;
    }

    string tmp = path + ".tmp";
    ofstream file(tmp);

    if (!file){
        return false;
    }

    file << next.device << ' ' << next.inode << ' ' << next.offset << ' ' << buffer.getSize() << '\n';

    for (int i = 0; i < buffer.getSize(); i++){
        Event e;

        if (!buffer.peek(i, e)){
            return false;
        }

        unique_ptr<JsonValue> json(e.toJson());
        file << JsonParser::stringify(json.get()) << '\n';
    }

    file.close();
    return file && rename(tmp.c_str(), path.c_str()) == 0;
}

bool DiskBuffer::load(const string& path, FilePosition& next, RingBuffer<Event>& buffer){
    if (!buffer.isEmpty()){
        return false;
    }

    ifstream file(path);
    int count = 0;

    if (!(file >> next.device >> next.inode >> next.offset >> count) || count < 1 || count > 100 || count > buffer.getCapacity() || !next.inode || next.offset <= 0){
        return false;
    }

    string line;

    if (!getline(file, line) || !line.empty()){
        return false;
    }

    Event events[100];

    for (int i = 0; i < count; i++){
        if (!getline(file, line)){
            return false;
        }

        unique_ptr<JsonValue> json(JsonParser::parse(line));

        if (!json || json->getType() != JSON_OBJECT){
            return false;
        }
        Event& e = events[i];

        auto get = [&](const char* key, string& value){
            JsonValue* field = json->find(key);

            if (!field || field->getType() != JSON_STRING){
                return false;
            }

            value = field->getValue();
            return true;
        };

        if (!get("timestamp", e.timestamp) || !get("hostname", e.hostname) || !get("source", e.source) || !get("event_type", e.eventType) || !get("severity", e.severity) || !get("user", e.user) || !get("process", e.process) || !get("command", e.command) || !get("raw_log", e.rawLog)){
            return false;
        }
    }
    if (file.peek() != EOF || file.bad()){
        return false;
    }

    for (int i = 0; i < count; i++){
        buffer.push(events[i]);
    }

    return true; 
}