#pragma once
#include <cstddef>
#include "lob/bytes.h"

// Calls f(message, size) for each message. Stops if the file ends in the middle of one.
template <typename F>
void forEachMessage(const char* data, std::size_t fileSize, F f) {
    std::size_t pos = 0;
    while (fileSize - pos >= 2) {
        const auto& len = *reinterpret_cast<const unsigned char(*)[2]>(data + pos);
        std::size_t size = readNumber(len);
        pos += 2;
        if (size > fileSize - pos) break;       // written this way so it can't wrap around
        f(data + pos, size);
        pos += size;
    }
}
