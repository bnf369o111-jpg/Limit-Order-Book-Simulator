#pragma once
#include <iostream>

inline int failures = 0;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            std::cout << "  FAILED at line " << __LINE__ << ": " << #cond << "\n";   \
            failures++;                                                              \
        }                                                                            \
    } while (0)

#define RUN(test)                                                                    \
    do {                                                                             \
        int before = failures;                                                       \
        test();                                                                      \
        std::cout << (failures == before ? "PASS " : "FAIL ") << #test << "\n";      \
    } while (0)

inline int testResult() { return failures == 0 ? 0 : 1; }