#ifndef DISKBUFFER_HPP
#define DISKBUFFER_HPP

#include "event.hpp"
#include "ringbuffer.hpp"
#include "fileposition.hpp"

class DiskBuffer{
public:
    static bool save(const std::string& path, const FilePosition& next, const RingBuffer<Event>& buffer);
    static bool load(const std::string& path, FilePosition& next, RingBuffer<Event>& buffer);
};

#endif