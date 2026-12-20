#include "logger.h"

// -------------------------------------------
// Constructor
// -------------------------------------------
SimpleSerialLogger::SimpleSerialLogger(bool enableColor)
    : hs(nullptr), useColor(enableColor)
{
}

// -------------------------------------------
// Initialize with a real HardwareSerial object
// -------------------------------------------
void SimpleSerialLogger::initialize(HardwareSerial& serial)
{
    hs = &serial;
}

// -------------------------------------------
// Append to the history (oldest lines are dropped)
// -------------------------------------------
void SimpleSerialLogger::appendHistory(const char* line)
{
    history.append(line);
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
const char* SimpleSerialLogger::getHistory()
{
    return history.c_str();
}

uint16_t SimpleSerialLogger::historySize()
{
    return LOG_HISTORY_CAPACITY_BYTES;
}
