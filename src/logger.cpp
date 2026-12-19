#include "logger.h"

// -------------------------------------------
// Constructor
// -------------------------------------------
SimpleSerialLogger::SimpleSerialLogger(bool enableColor)
    : hs(nullptr), useColor(enableColor)
{
    history.reserve(LOG_HISTORY_CAPACITY_BYTES);
    history = "";
}

// -------------------------------------------
// Initialize with a real HardwareSerial object
// -------------------------------------------
void SimpleSerialLogger::initialize(HardwareSerial& serial)
{
    hs = &serial;
}

// -------------------------------------------
// Append safely (trim from front if needed)
// -------------------------------------------
void SimpleSerialLogger::appendHistory(const char* line)
{
    size_t incoming = strlen(line);

    // Trim until enough room
    while (history.length() + incoming > LOG_HISTORY_CAPACITY_BYTES) {
        int nl = history.indexOf('\n');
        if (nl < 0)
            history.remove(0, incoming);   // fallback
        else
            history.remove(0, nl + 1);
    }

    history += line;
}

// -------------------------------------------
void SimpleSerialLogger::info(const char *msg)
{
    if (!hs) return;

    if (useColor) hs->print(GREEN);
    hs->print("[INFO] ");
    hs->println(msg);
    if (useColor) hs->print(RESET);

    // Store history WITHOUT color codes
    String line = "[INFO] ";
    line += msg;
    line += "\n";
    appendHistory(line.c_str());
}

// -------------------------------------------
void SimpleSerialLogger::warn(const char *msg)
{
    if (!hs) return;

    if (useColor) hs->print(YELLOW);
    hs->print("[WARN] ");
    hs->println(msg);
    if (useColor) hs->print(RESET);

    String line = "[WARN] ";
    line += msg;
    line += "\n";
    appendHistory(line.c_str());
}

// -------------------------------------------
void SimpleSerialLogger::error(const char *msg)
{
    if (!hs) return;

    if (useColor) hs->print(RED);
    hs->print("[ERROR] ");
    hs->println(msg);
    if (useColor) hs->print(RESET);

    String line = "[ERROR] ";
    line += msg;
    line += "\n";
    appendHistory(line.c_str());
}

// -------------------------------------------
const String* SimpleSerialLogger::getHistory()
{
    return &history;
}

uint16_t SimpleSerialLogger::historySize()
{
    return LOG_HISTORY_CAPACITY_BYTES;
}
