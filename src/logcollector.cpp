#include "logcollector.hpp"
#include "directorywatch.hpp"
#include "eventfilter.hpp"
#include "logparser.hpp"
#include "sender.hpp"

#include <charconv>
#include <fstream>
#include <iostream>
#include <unistd.h>

using namespace std;

struct Source{
    string name;
    string path;
    streamoff offset = 0;
    time_t historyTime = 0;
};

static string fileName(const string& name){
    if (name == "syslog") return "syslog";
    if (name == "auth") return "auth.log";
    if (name == "auditd") return "audit.log";
    if (name == "bash_history") return ".bash_history";

    return "";
}

static bool readHistoryTime(const string& line, time_t& stamp){

    if (line.size() < 2 || line[0] != '#'){
        return false;
    }

    time_t value{};

    const char* end = line.data() + line.size();

    auto result = from_chars(line.data() + 1, end, value);

    if (result.ec != errc{} || result.ptr != end || value <= 0){
        return false;
    }

    stamp = value;

    return true;
}

static bool collect(Source& source, const AgentConfig& config, const LogParser& parser, RingBuffer<Event>& buffer){
    ifstream file(source.path);

    if (!file){
        return errno == ENOENT;
    }

    file.seekg(source.offset);

    if (!file){
        return false;
    }

    string line;

    while (!buffer.isFull() && buffer.getSize() < config.batchSize && getline(file, line)){
        if (file.eof()){
            break;
        }

        source.offset = file.tellg();

        if (source.offset < 0){
            return false;
        }

        if (source.name == "bash_history" && readHistoryTime(line, source.historyTime)){
            continue;
        }

        Event event;

        bool parsed = parser.parse(source.name, line, event, source.historyTime);

        source.historyTime = 0;

        if (!parsed){
            if (!line.empty()){
                cerr << "Unrecognized record in " << source.name << endl;
            }

            continue;
        }

        if (EventFilter::accepts(event, config)){
            buffer.push(event);
        }
    }

    return !file.bad();
}

int LogCollector::run(const AgentConfig& config, const string& directory){
    DirectoryWatch watch;

    if (!watch.start(directory)){
        perror("inotify");
        return 1;
    }

    Source sources[4];

    int count = 0;
    string name;

    for (int i = 0; i < config.sources.getSize(); i++){
        config.sources.get(i, name);

        bool duplicate = false;

        for (int j = 0; j < count; j++){
            if (sources[j].name == name){
                duplicate = true;
            }
        }

        if (duplicate) continue;

        if (count == 4 || fileName(name).empty()){
            return 1;
        }

        sources[count].name = name;

        sources[count].path = directory + "/" + fileName(name);
        count++;
    }

    LogParser parser;
    Sender sender(config);
    RingBuffer<Event> buffer(config.bufferCapacity);

    cout << "Watching " << directory << ", sources: " << count << endl;

    int first = 0;

    while (true){
        for (int i = 0; i < count; i++){
            Source& source = sources[(first + i) % count];

            if (!collect(source, config, parser, buffer)){
                cerr << "Read error: " << source.path << endl;
                return 1;
            }

            if (buffer.isFull() || buffer.getSize() >= config.batchSize){
                break;
            }
        }

        int pending = buffer.getSize();

        if (pending > 0){
            string error;

            while (!sender.sendBatch(buffer, error)){
                cerr << error << ", remaining: " << buffer.getSize() << endl;

                sleep(config.reconnectInterval);
            }

            cout << "Confirmed: " << pending << endl;

            first = (first + 1) % count;

            continue;
        }
        if (!watch.waitForChange(1000)){
            perror("inotify");
            return 1;
        }
    }
}