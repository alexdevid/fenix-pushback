#include "messages.h"
#include <cstdio>

void notify(const char* message) {
    // One write avoids a separate console entry for the newline.
    char line[256];
    const int length = std::snprintf(line, sizeof(line), "[PushbackWASM] %s\n", message);
    if (length > 0 && length < static_cast<int>(sizeof(line))) {
        std::fwrite(line, 1, length, stdout);
    }
}
