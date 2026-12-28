#pragma once
#include <cstdint>

template <int N>                               
std::uint64_t readNumber(const unsigned char (&bytes)[N]) {
    static_assert(N <= 8, "the number must fit in 64 bits");
    std::uint64_t value = 0;
    for (int i = 0; i < N; i++) value = (value << 8) | bytes[i];
    return value;
}

template <int N>
void writeNumber(unsigned char (&bytes)[N], std::uint64_t value) {
    for (int i = N - 1; i >= 0; i--) {
        bytes[i] = value & 255;
        value >>= 8;
    }
}
