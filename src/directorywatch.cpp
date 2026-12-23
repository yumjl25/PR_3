#include "directorywatch.hpp"
#include <sys/inotify.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>

using namespace std;

DirectoryWatch::~DirectoryWatch(){
    if (fd >= 0){
        close(fd);
    }
}

bool DirectoryWatch::start(const string& path){
    if (fd >= 0){
        errno = EALREADY;
        return false;
    }

    fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);

    if (fd < 0){
        return false;
    }

    if (!addDirectory(path)){
        int error = errno;

        close(fd);
        fd = -1;

        errno = error;
        return false;
    }

    return true;
}

bool DirectoryWatch::addDirectory(const string& path){
    if (fd < 0){
        errno = EBADF;
        return false;
    }

    int wd = inotify_add_watch(fd, path.c_str(), IN_ONLYDIR | IN_CREATE | IN_MODIFY | IN_CLOSE_WRITE | IN_MOVED_FROM | IN_MOVED_TO | IN_DELETE | IN_MOVE_SELF | IN_DELETE_SELF);

    return wd >= 0;
}

bool DirectoryWatch::waitForChange(int timeoutMs){
    if (fd < 0){
        errno = EBADF;
        return false;
    }

    pollfd watch{fd, POLLIN, 0};

    int ready = poll(&watch, 1, timeoutMs);

    if (ready == 0){
        return true;
    }

    if (ready < 0){
        return errno == EINTR;
    }

    if (!(watch.revents & POLLIN)){
        errno = EIO;
        return false;
    }

    alignas(inotify_event) char changes[8192];

    ssize_t n = read(fd, changes, sizeof(changes));

    if (n < 0){
        return errno == EAGAIN || errno == EINTR;
    }

    for (ssize_t i = 0; i < n; ){
        auto* event = reinterpret_cast<const inotify_event*>(
            changes + i
        );

        if (event->mask & (IN_IGNORED | IN_MOVE_SELF | IN_DELETE_SELF)){
            errno = ENOENT;
            return false;
        }

        i += sizeof(inotify_event) + event->len;
    }

    return true;
}

