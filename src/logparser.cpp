#include "logparser.hpp"
#include <unistd.h>
#include <regex.h>
#include <charconv>
#include <cstring>

using namespace std;

LogParser::LogParser(){
    char name[256]{};
    host = gethostname(name, sizeof(name)) == 0 ?  name : "localhost";
}

static string utc(time_t seconds){
    tm t{};
    char out[21];

    if (!gmtime_r(&seconds, &t) ||
        !strftime(out, sizeof(out), "%FT%TZ", &t)){
        return "";
    }

    return out;
}

static string normalize(const string& stamp){
    tm t{};

    time_t now = time(nullptr);

    if (stamp.size() == 15){
        localtime_r(&now, &t);

        char* end = strptime(stamp.c_str(), "%b %d %T", &t);

        if (!end || *end) return "";

        t.tm_isdst = -1;

        time_t seconds = mktime(&t);

        if (seconds > now + 86400){
            t.tm_year--;
            t.tm_isdst = -1;
            seconds = mktime(&t);
        }

        return utc(seconds);
    }

    char* end = strptime(stamp.c_str(), "%FT%T", &t);

    if (!end) return "";

    if (*end == '.'){
        ++end;

        size_t digits = strspn(end, "0123456789");

        if (!digits) return "";

        end += digits;
    }

    long offset = 0;

    if (strcmp(end, "Z") != 0){
        if ((*end != '+' && *end != '-') || strlen(end) != 6 || end[3] != ':'){
            return "";
        }

        end = strptime(end, "%z", &t);

        if (!end || *end) return "";

        offset = t.tm_gmtoff;
    }

    return utc(timegm(&t) - offset);
}

struct HeaderPattern{
    regex_t pattern{};

    bool ready = regcomp(&pattern,
        R"(^([0-9][^ ]+|[A-Za-z]{3} +[0-9]{1,2} [0-9:]{8}) +([^ ]+) +([[:alnum:]_.@/-]+|\([[:alnum:]_.@/-]+\))(\[[0-9]+\]|\])?: *(.*)$)",
        REG_EXTENDED) == 0;

    ~HeaderPattern(){
        if (ready){
            regfree(&pattern);
        }
    }
};

bool LogParser::systemLine(const string& line, Event& e){
    static HeaderPattern header;
    regmatch_t m[6];
    if (!header.ready || regexec(&header.pattern, line.c_str(), 6, m, 0)){
        return false;
    }

    auto part = [&](int i){
        return line.substr(m[i].rm_so, m[i].rm_eo - m[i].rm_so);
    };

    e.timestamp = normalize(part(1));
    e.hostname = part(2);
    e.process = part(3);
    if (e.process.front() == '('){
        e.process = e.process.substr(1, e.process.size() - 2);
    }

    string msg = part(5);

    e.eventType = e.source == "auth" ? "auth_message" : "system_message";

    if (e.process == "sshd" || e.process == "sshd-session"){
        bool failed = msg.find("Failed password for ") == 0;

        if (failed || msg.find("Accepted password for ") == 0 || msg.find("Accepted publickey for ") == 0){
            size_t pos = msg.find(" for ") + 5;

            if (msg.compare(pos, 13, "invalid user ") == 0){
                pos += 13;
            }

            e.user = msg.substr(pos, msg.find(' ', pos) - pos);

            e.eventType = failed ? "authentication_failure" : "user_login";

            if (failed){
                e.severity = "medium";
            }
        }
    }else if (msg.find("pam_unix(") == 0 && msg.find(":session): ") != string::npos){
        const string prefix = msg.substr(0, msg.find(":session): ") + 11);

        const string opened = prefix + "session opened for user ";

        const string closed = prefix + "session closed for user ";

        bool opening = msg.find(opened) == 0;

        if (opening || msg.find(closed) == 0){

            size_t start = opening ? opened.size() : closed.size();

            e.user = msg.substr(start, msg.find_first_of(" (", start) - start);

            e.eventType = opening ? "session_opened" : "session_closed";
        }
    }else if (e.process == "sudo" && msg.find("COMMAND=") != string::npos){
        e.user = msg.substr(0, msg.find_first_of(" :"));

        e.command = msg.substr(msg.find("COMMAND=") + 8);

        e.eventType = "sudo_command";
        e.severity = "medium";
    }

    return !e.timestamp.empty();
}

static string field(const string& line, const string& key, bool* quoted = nullptr){
    size_t i = 0;

    while (i < line.size()){
        i = line.find_first_not_of(" \t'\x1d", i);

        if (i == string::npos) break;

        size_t eq = line.find_first_of("= \t'\x1d", i);

        if (eq == string::npos) break;

        if (line[eq] != '='){
            i = eq + 1;
            continue;
        }

        size_t start = eq + 1;

        if (line[start] == '\''){
            i = start + 1;
            continue;
        }

        bool inQuotes = line[start] == '"';

        if (inQuotes){
            ++start;
        }

        size_t end = line.find_first_of(inQuotes ? "\"" : " \t'\x1d", start);

        if (end == string::npos){
            if (inQuotes) return "";
            end = line.size();
        }

        if (line.compare(i, eq - i, key) == 0){
            if (quoted){
                *quoted = inQuotes;
            }

            return line.substr(start, end - start);
        }

        i = end + 1;
    }

    return "";
}

static string decodeCommand(const string& hex){
    if (hex.size() % 2){
        return hex;
    }

    string text;

    for (size_t i = 0; i < hex.size(); i += 2){
        unsigned int byte = 0;

        const char* p = hex.data() + i;

        auto r = from_chars(p, p + 2, byte, 16);

        if (r.ec != errc{} || r.ptr != p + 2 || byte < 32 || byte == 127){
            return hex;
        }

        text += static_cast<char>(byte);
    }

    return text;
}

bool LogParser::auditLine(const string& line, Event& e){
    string msg = field(line, "msg");
    if (msg.find("audit(") != 0){
        return false;
    }

    size_t end = msg.find_first_of(".:", 6);

    if (end == string::npos || end == 6){
        return false;
    }

    time_t seconds{};

    auto result = from_chars(msg.data() + 6, msg.data() + end, seconds);

    if (result.ec != errc{} || result.ptr != msg.data() + end || seconds < 0){
        return false;
    }

    e.timestamp = utc(seconds);

    e.eventType = field(line, "type");

    e.process = field(line, "comm");

    if (e.process.empty()){
        e.process = field(line, "exe");

        size_t slash = e.process.rfind('/');

        if (slash != string::npos){
            e.process.erase(0, slash + 1);
        }
    }

    e.user = field(line, "AUID");

    if (e.user.empty() || e.user == "unset"){
        e.user = field(line, "UID");
    }

    if (e.user.empty()){
        e.user = field(line, "uid");
    }

    if (e.user.empty()){
        e.user = field(line, "acct");
    }

    bool quoted = false;

    e.command = field(line, "cmd", &quoted);

    if (!quoted && e.eventType == "USER_CMD"){
        e.command = decodeCommand(e.command);
    }

    if (field(line, "res") == "failed" || field(line, "success") == "no"){

        e.severity = "medium";
    }

    return !e.eventType.empty() && !e.timestamp.empty();
}

bool LogParser::parse(const string& source, const string& line, Event& event, time_t history_time) const {
    if (line.empty()) return false;

    Event e;

    e.source = source;
    e.rawLog = line;
    e.hostname = host;
    e.severity = "low";

    if (source == "bash_history"){
        e.timestamp = utc(history_time ? history_time : time(nullptr));
        
        e.eventType = "shell command";
        e.process = "bash";
        e.command = line;
    }else if (source == "auditd"){
        if (!auditLine(line, e)){
            return false;
        }
    }else if (source == "syslog" || source == "auth"){
        if (!systemLine(line, e)){
            return false;
        }
    }else{
        return false;
    }
    event = e;
    return true;
}