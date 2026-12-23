#ifndef FILEPOSITION_HPP
#define FILEPOSITION_HPP

#include <string>
#include <sys/stat.h>

struct FilePosition{
    dev_t device = 0;
    ino_t inode = 0;
    off_t offset = 0;

    bool matches(const struct stat& info) const;

    bool load(const std::string& path);

    bool save(const std::string& path) const;
};

#endif