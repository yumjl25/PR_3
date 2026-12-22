#include "directorywatch.hpp"
#include "logparser.hpp"

#include <fstream>
#include <iostream>
#include <cstdio>

using namespace std;

int main(){
    DirectoryWatch watch;

    if (!watch.start("demo")){
        perror("demo");
        return 1;
    }

    LogParser parser;

    streamoff offset = 0;

    cout << "Watching demo/syslog" << endl;

    while (true){
        ifstream file("demo/syslog");

        if (file){
            file.seekg(offset);

            string line;

            while (getline(file, line)){
                if (file.eof()) break;

                offset = file.tellg();

                Event e;

                if (parser.parse("syslog", line, e)){
                    cout << e.timestamp << " | "
                         << e.process << " | "
                         << e.eventType << endl;
                }
                else{
                    cerr << "Unrecognized record" << endl;
                }
            }
        }

        if (!watch.waitForChange(-1)){
            perror("inotify");
            return 1;
        }
    }
}