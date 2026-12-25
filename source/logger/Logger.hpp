#pragma once
/* Backend messages go to the emulator log, tagged [amiibo]. Only the format string is printed. */
#include <cstring>
#include "lib.hpp"
struct Logger {
    template <typename... A> static void log(const char* text, A...) {
        char line[160] = "[amiibo] ";
        std::strncat(line, text, sizeof(line) - 10);
        svcOutputDebugString(line, std::strlen(line));
    }
};
