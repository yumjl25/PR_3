#include "daemon.hpp"

#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <cstdlib>

bool daemonize(){
    pid_t pid = fork();

    if (pid < 0){
        return false;
    } 

    if (pid > 0){
        _exit(EXIT_SUCCESS);
    }

    if (setsid() == -1){
        return false;
    }

    pid = fork();

    if (pid < 0){
        return false;
    }

    if (pid > 0){
        _exit(EXIT_SUCCESS);
    }

    umask(027);

    int input = open("/dev/null", O_RDONLY);

    if (input == -1){
        return false;
    }

    int output = open("server.log", O_WRONLY | O_CREAT | O_APPEND, 0640);

    if (output == -1){
        close(input);
        return false;
    }

    bool success = dup2(input, STDIN_FILENO) != -1 && dup2(output, STDOUT_FILENO) != -1 && dup2(output, STDERR_FILENO) != -1;
    close(input);
    close(output);

    return success;
}