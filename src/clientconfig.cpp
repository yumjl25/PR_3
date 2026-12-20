#include "clientconfig.hpp"

using namespace std;

bool parseClientArgs(int argc, char* argv[], ClientConfig& config, string& error){
    error.clear();

for (int i = 1; i < argc; i++){
        string arg = argv[i];

        if (arg != "--host" && arg != "--port" && arg != "--database" && arg != "--query"){
            error = "Unknown argument: " + arg;
            return false;
        }

        if (i + 1 >= argc){
            error = "Missing value for " + arg;
            return false;
        }

        string value = argv[++i];

        if (value.empty() || value.substr(0, 2) == "--"){
            error = "Invalid value for " + arg;
            return false;
        }

        if (arg == "--host"){
            config.host = value;
        }
        else if (arg == "--port"){
            int port = 0;

            for (size_t j = 0; j < value.size(); j++){
                if (value[j] < '0' || value[j] > '9'){
                    error = "Invalid port";
                    return false;
                }

                port = port * 10 + (value[j] - '0');

                if (port > 65535){
                    error = "Invalid port";
                    return false;
                }
            }

            if (port == 0){
                error = "Invalid port";
                return false;
            }

            config.port = static_cast<uint16_t>(port);
        }
        else if (arg == "--database"){
            config.database = value;
        }
        else if (arg == "--query"){
            config.query = value;
        }
    }

    if (config.database.empty()){
        error = "Database name required";
        return false;
    }

    return true;
}
