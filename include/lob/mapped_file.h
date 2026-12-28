#pragma once
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstddef>
#include <stdexcept>
#include <string>

// Owns an open file. It is its own class so that the file is closed even if
// MappedFile's constructor throws halfway (the bug we found in Lesson 4).
class OpenFile {
public:
    explicit OpenFile(const std::string& path) : fd(open(path.c_str(), O_RDONLY)) {
        if (fd < 0) throw std::runtime_error("can't open " + path);
    }
    ~OpenFile() { close(fd); }
    OpenFile(const OpenFile&) = delete;
    OpenFile& operator=(const OpenFile&) = delete;

    int number() const { return fd; }

private:
    int fd;
};

class MappedFile {
public:
    explicit MappedFile(const std::string& path) : file(path) {
        struct stat st;
        if (fstat(file.number(), &st) != 0) throw std::runtime_error("can't read the size of " + path);
        length = static_cast<std::size_t>(st.st_size);
        if (length == 0) throw std::runtime_error(path + " is empty");
        void* p = mmap(nullptr, length, PROT_READ, MAP_PRIVATE, file.number(), 0);
        if (p == MAP_FAILED) throw std::runtime_error("can't map " + path);
        start = static_cast<const char*>(p);
    }
    ~MappedFile() { munmap(const_cast<char*>(start), length); }
    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;

    const char* data() const { return start; }
    std::size_t size() const { return length; }

private:
    OpenFile file;
    const char* start = nullptr;
    std::size_t length = 0;
};
