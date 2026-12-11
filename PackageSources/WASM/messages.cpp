#include "messages.h"
#include <cstdio>
#include <string>
#include <vector>
#include <MSFS/MSFS_CommBus.h>

void notify(const char* message) {
    // One write avoids a separate console entry for the newline.
    char line[256];
    const int length = std::snprintf(line, sizeof(line), "[PushbackWASM] %s\n", message);
    if (length > 0 && length < static_cast<int>(sizeof(line))) {
        std::fwrite(line, 1, length, stdout);
    }
}

namespace {
    struct Notification {
        std::string text;
        int remaining;
    };

    std::vector<Notification> pending;

    void send(const char* event, const std::string& text) {
        fsCommBusCall(event, text.c_str(),
            static_cast<unsigned int>(text.size()), FsCommBusBroadcast_JS);
    }
}

static void showMessage(const char* message, bool warning) {
    notify(message);
    for (auto& notification : pending) {
        if (notification.text == message) {
            notification.remaining = 5;
            return;
        }
    }
    send(warning ? "alexdevid.pushback.warning" : "alexdevid.pushback.message", message);
    pending.push_back({message, 5});
}

void userMessage(const char* message) { showMessage(message, false); }
void userWarning(const char* message) { showMessage(message, true); }

void updateMessages() {
    for (auto it = pending.begin(); it != pending.end();) {
        if (--it->remaining <= 0) {
            send("alexdevid.pushback.hide", it->text);
            it = pending.erase(it);
        } else {
            ++it;
        }
    }
}

void clearMessages() {
    for (const auto& notification : pending)
        send("alexdevid.pushback.hide", notification.text);
    pending.clear();
}
