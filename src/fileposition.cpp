#include "fileposition.hpp"
#include <fstream>
#include <cstdio>
#include <cerrno>

using namespace std;

bool FilePosition::matches(const struct stat& info) const{
    return device == info.st_dev && inode == info.st_ino;
}

bool FilePosition::load(const string& path){
    struct stat info{};

    if (stat(path.c_str(), &info) < 0){
        return errno == ENOENT;
    }

    ifstream file(path);

    FilePosition tmp;

    if (!(file >> tmp.device >> tmp.inode >> tmp.offset)){
        return false;
    }

    file >> ws;

    if (!file.eof() || tmp.offset < 0 || !tmp.inode){
        return false;
    }

    *this = tmp;

    return true;
}

bool FilePosition::save(const string& path) const{
    string tmp = path + ".tmp";

    ofstream file(tmp);

    file << device << ' ' << inode << ' ' << offset << '\n';

    file.close();

    if (!file){
        return false;
    }

    return rename(tmp.c_str(), path.c_str()) == 0;
}