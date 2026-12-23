#ifndef DIRECTORYWATCH_HPP
#define DIRECTORYWATCH_HPP

#include <string>

class DirectoryWatch{
private:
    int fd = -1;
public:
    DirectoryWatch() = default;
    ~DirectoryWatch();

    DirectoryWatch(const DirectoryWatch&) = delete;
    DirectoryWatch& operator=(const DirectoryWatch&) = delete;

    bool start(const std::string& path);
    bool waitForChange(int timeoutMs);
    bool addDirectory(const std::string& path);
};

#endif