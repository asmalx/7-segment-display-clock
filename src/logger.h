// Logger.h
#pragma once
#include "Arduino.h"

class Logger
{
public:
    virtual void info(const char *msg) = 0;
    virtual void warn(const char *msg) = 0;
    virtual void error(const char *msg) = 0;

    virtual const String *getHistory() = 0;
    virtual uint16_t historySize() = 0;
};

class NullLogger : public Logger
{
public:
    void info(const char *msg) override {}
    void warn(const char *msg) override {}
    void error(const char *msg) override {}

    const String *getHistory() override { return nullptr; }
    uint16_t historySize() override { return 0; };
};

class SimpleSerialLogger : public Logger
{
private:
    static constexpr size_t LOG_HISTORY_CAPACITY_BYTES = 5 * 1024;

    // optional ANSI colors
    static constexpr const char *GREEN  = "\033[32m";
    static constexpr const char *YELLOW = "\033[33m";
    static constexpr const char *RED    = "\033[31m";
    static constexpr const char *RESET  = "\033[0m";

    String history;
    HardwareSerial* hs;
    bool useColor;

    void appendHistory(const char* line);

public:
    explicit SimpleSerialLogger(bool enableColor = true);

    void initialize(HardwareSerial& serial);

    void info(const char *msg) override;
    void warn(const char *msg) override;
    void error(const char *msg) override;

    const String* getHistory() override;
    uint16_t historySize() override;
};