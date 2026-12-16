#pragma once
// Tiny assert-style helpers. Unlike assert(), CHECK stays active in Release builds.
#include <cstdlib>
#include <iostream>

#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #cond "\n"; \
            std::exit(1);                                                             \
        }                                                                             \
    } while (0)

#define RUN(fn)                                  \
    do {                                         \
        fn();                                    \
        std::cout << "  ok  " << #fn << "\n";    \
    } while (0)
