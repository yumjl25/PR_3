#include "logparser.hpp"
#include <iostream>

using namespace std;

int main(int argc, char* argv[]){
    if (argc != 2){
        cerr << "Usage: ./check_logs <source>" << endl;
        return 1;
    }

    LogParser parser;
    Event event;

    string line;

    int success = 0;
    int failed = 0;

    while (getline(cin, line)){
        if (parser.parse(argv[1], line, event)){
            cout << event.timestamp << " | "
                 << event.hostname << " | "
                 << event.process << " | "
                 << event.eventType << " | "
                 << event.severity << endl;

            success++;
        }
        else{
            cerr << "Unrecognized record: " << line << endl;
            failed++;
        }
    }

    cout << "Parsed: " << success << endl;
    cout << "Failed: " << failed << endl;

    return 0;
}