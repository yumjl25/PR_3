#include "fileposition.hpp"
#include "logcollector.hpp"
#include "logparser.hpp"
#include "eventfilter.hpp"
#include "diskbuffer.hpp"
#include "sender.hpp"
#include "directorywatch.hpp"
#include <sys/stat.h>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
#include <fstream>
#include <iostream>
#include <charconv>
#include <cstdio>
#include <cstdlib>

using namespace std;

struct Source{
    string name, path, state;
    FilePosition pos;
    int fd = -1;
    ~Source(){ if (fd >= 0) close(fd); }

    bool openFile(){
        string target = path;
        struct stat old{};
        if (pos.inode && stat((path + ".1").c_str(), &old) == 0 && pos.matches(old)){
            target += ".1";
        }
        fd = open(target.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
        if (fd < 0) return errno == ENOENT;
        struct stat st{};
        if (fstat(fd, &st) || !S_ISREG(st.st_mode)) return false;
        if (!pos.matches(st)){
            pos = {st.st_dev, st.st_ino, 0};
            return pos.save(state);
        }
        return true;
    }
};

static bool deliver(Source& s, const FilePosition& next, const AgentConfig& cfg, Sender& sender, RingBuffer<Event>& buffer){
    int count = buffer.getSize();

    string error;

    while (!buffer.isEmpty()){

        if (!sender.sendBatch(buffer, error)){
            cerr << error << ", saved on disk: " << s.name << endl;
            sleep(cfg.reconnectInterval);
        }
    }

    if (!next.save(s.state)){
        return false;
    }

    s.pos = next;

    if (unlink((s.state + ".pending").c_str()) != 0){
        return false;
    }

    cout << s.name << " confirmed: " << count << endl;

    return true;
}

static int collect(Source& s, const AgentConfig& cfg, Sender& sender, const LogParser& parser, RingBuffer<Event>& buffer){
    string path = s.state + ".pending";

    struct stat saved{};

    if (lstat(path.c_str(), &saved) == 0){

        FilePosition next;

        if (!S_ISREG(saved.st_mode) ||
            !DiskBuffer::load(path, next, buffer)){

            cerr << "Cannot restore " << path << endl;

            return -1;
        }

        if (s.pos.device == next.device && s.pos.inode == next.inode && s.pos.offset == next.offset){
            Event ignored;

            while (buffer.pop(ignored)){}

            if (unlink(path.c_str()) != 0){
                return -1;
            }
        }
        else{
            cout << "Restoring " << s.name << ": " << buffer.getSize() << endl;

            if (!deliver(s, next, cfg, sender, buffer)){
                return -1;
            }
        }

        return 1;
    }

    if (errno != ENOENT){
        return -1;
    }

    if (s.fd < 0 && !s.openFile()) return -1;
    if (s.fd < 0) return 0;

    struct stat st{};
    if (fstat(s.fd, &st)) return -1;

    if (st.st_size < s.pos.offset){
        s.pos.offset = 0;

        if (!s.pos.save(s.state)) return -1;
    }

    off_t cursor = s.pos.offset, complete = cursor;

    string line;

    time_t historyTime = 0;
    char block[8192];
    bool full = false;

    while (!full && cursor < st.st_size){
        ssize_t n = pread(s.fd, block, sizeof(block), cursor);

        if (n < 0) return -1;
        if (!n) break;

        for (ssize_t i = 0; i < n; i++){
            ++cursor;
            if (block[i] != '\n'){
                if (line.size() >= 65536){
                    cerr << "Oversized record in " << s.name << endl;
                    return -1;
                }
                line += block[i];
                continue;
            }
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (s.name == "bash_history" && line.size() > 1 && line[0] == '#'){
                time_t stamp{};
                auto r = from_chars(line.data()+1, line.data()+line.size(), stamp);
                if (r.ec == errc{} && r.ptr == line.data()+line.size() && stamp > 0){
                    historyTime = stamp;
                    line.clear();
                    continue;
                }
            }
            Event e;
            if (parser.parse(s.name, line, e, historyTime)){
                //if (EventFilter::accepts(e, cfg)) buffer.push(e);
                if (EventFilter::accepts(e, cfg)){
                    cout << "Accepted: " << e.process << endl;

                    if (!buffer.push(e)){
                        cerr << "Buffer push failed" << endl;
                    }

                    cout << "Buffer size: " << buffer.getSize() << endl;
                }
                else{
                    cout << "Filtered: " << e.process
                        << " " << e.severity << endl;
                }
            }else if (!line.empty()){
                cerr << "Skipped unrecognized " << s.name << " record at " << complete << endl;
            }
            historyTime = 0;
            line.clear();
            complete = cursor;
            full = buffer.isFull() || buffer.getSize() >= cfg.batchSize;
            if (full) break;
        }
    }

    FilePosition next = s.pos;

    next.offset = complete;

    if (!buffer.isEmpty()){

        if (!DiskBuffer::save(path, next, buffer)){
            return -1;
        }

        if (!deliver(s, next, cfg, sender, buffer)){
            return -1;
        }
    }
    else if (complete != s.pos.offset){

        if (!next.save(s.state)){
            return -1;
        }

        s.pos = next;
    }

    if (full) return 1;
    struct stat current{};
    if (!stat(s.path.c_str(), &current) && !s.pos.matches(current)){
        if (fstat(s.fd, &st)) return -1;
        if (st.st_size > cursor) return 1;
        close(s.fd);
        s.fd = -1;
        s.pos = {};
        return 1;
    }
    return 0;
}

int LogCollector::run(const AgentConfig& cfg, const string& dir, bool systemMode){
    string home;

    if (systemMode){
        const char* value = getenv("HOME");

        if (!value || value[0] != '/'){
            cerr << "HOME is not set correctly" << endl;
            return 1;
        }

        home = value;
    }

    string state = systemMode ? home + "/.siem-state" : dir + "/.siem-state";   

        if (mkdir(state.c_str(), 0700) && errno != EEXIST){
        perror("state directory");
        return 1;
    }

    int lock = open(state.c_str(), O_DIRECTORY | O_NOFOLLOW | O_RDONLY);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB)){
        perror("state lock");
        if (lock >= 0) close(lock);
        return 1;
    }

    DirectoryWatch watch;

    if (systemMode){
        if (!watch.start("/var/log")){
            perror("/var/log");
            close(lock);
            return 1;
        }

        for (int i = 0; i < cfg.sources.getSize(); i++){
            string source;
            cfg.sources.get(i, source);

            if (source == "auditd"){
                if (!watch.addDirectory("/var/log/audit")){
                    perror("/var/log/audit");
                    close(lock);
                    return 1;
                }
            }

            if (source == "bash_history"){
                if (!watch.addDirectory(home)){
                    perror("Home directory");
                    close(lock);
                    return 1;
                }
            }
        }
    }
    else{
        if (!watch.start(dir)){
            perror("inotify");
            close(lock);
            return 1;
        }
    }

    Source sources[4];
    int count = 0;
    string name;
    int status = 0;
    for (int i = 0; i < cfg.sources.getSize(); i++){
        cfg.sources.get(i, name);
        bool duplicate = false;
        for (int j = 0; j < count; j++) if (sources[j].name == name) duplicate = true;
        if (duplicate) continue;
        if (count == 4){ status = 1; break; }
        Source& s = sources[count++];
        s.name = name;

        string file;

        if (name == "auditd"){
            file = "audit.log";
        }
        else if (name == "auth"){
            file = "auth.log";
        }
        else if (name == "bash_history"){
            file = ".bash_history";
        }
        else{
            file = "syslog";
        }

        if (systemMode){
            if (name == "auditd"){
                s.path = "/var/log/audit/" + file;
            }
            else if (name == "bash_history"){
                s.path = home + "/" + file;
            }
            else{
                s.path = "/var/log/" + file;
            }
        }
        else{
            s.path = dir + "/" + file;
        }

        s.state = state + "/" + name;
        if (!s.pos.load(s.state)){ cerr << "Invalid state: " << name << endl; status = 1; break; }

        if (systemMode && s.pos.inode == 0){
            struct stat info{};

            if (stat(s.path.c_str(), &info) == 0){
                if (!S_ISREG(info.st_mode)){
                    cerr << "Invalid source: " << s.path << endl;
                    status = 1;
                    break;
                }

                s.pos.device = info.st_dev;
                s.pos.inode = info.st_ino;
                s.pos.offset = info.st_size;

                if (!s.pos.save(s.state)){
                    cerr << "Cannot save initial position: " << s.name << endl;
                    status = 1;
                    break;
                }
            }
            else if (errno != ENOENT){
                perror(s.path.c_str());
                status = 1;
                break;
            }
        }
    }

    Sender sender(cfg);
    LogParser parser;
    RingBuffer<Event> buffer(cfg.bufferCapacity);

    if (!status){
        cout << "Watching " << (systemMode ? "system logs" : dir) << ", sources: " << count << endl;

        for (int i = 0; i < count; i++){
            cout << sources[i].name << " -> " << sources[i].path << endl;
        }
    }

    while (!status){
        bool more = false;
        for (int i = 0; i < count; i++){
            int result = collect(sources[i], cfg, sender, parser, buffer);
            if (result < 0){ cerr << "Read/state error: " << sources[i].path << endl; status = 1; break; }
            more |= result == 1;
        }
        if (status || more) continue;
        if (!watch.waitForChange(1000)){
            perror("watch directory");
            status = 1;
        }
    }
    close(lock);
    return status;
}
