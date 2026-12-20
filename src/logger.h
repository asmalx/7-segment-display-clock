#pragma once
#include <Arduino.h>
#include "log-history.h"

// Writes log lines to the serial port and keeps the newest 5 KB for the
// web page.
class Logger
{
public:
    static constexpr size_t HISTORY_BYTES = 5 * 1024;

    void initialize(Print &out) { serial = &out; }

    void info(const char *msg) { write("[INFO] ", msg); }
    void warn(const char *msg) { write("[WARN] ", msg); }
    void error(const char *msg) { write("[ERROR] ", msg); }

    void info(const String &msg) { info(msg.c_str()); }
    void warn(const String &msg) { warn(msg.c_str()); }
    void error(const String &msg) { error(msg.c_str()); }

    // newest log lines, oldest first
    const char *getHistory() const { return history.c_str(); }

private:
    Print *serial = nullptr;
    LogHistory<HISTORY_BYTES> history;

    void write(const char *tag, const char *msg)
    {
        String line = tag;
        line += msg;
        line += '\n';
        if (serial)
            serial->print(line);
        history.append(line.c_str());
    }
};
