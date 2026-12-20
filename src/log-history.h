#pragma once

#include <stddef.h>

/*
Keeps the newest log lines in a fixed buffer (no heap, no Arduino).

When a new line does not fit, the oldest complete lines are dropped.
A line longer than the whole buffer keeps only its end.
*/
template <size_t CAPACITY>
class LogHistory
{
public:
    LogHistory() { clear(); }

    void clear()
    {
        length = 0;
        buffer[0] = '\0';
    }

    void append(const char *line)
    {
        size_t incoming = 0;
        while (line[incoming] != '\0')
            incoming++;

        if (incoming >= CAPACITY)
        {
            // keep only the end of a line that is too long
            line += incoming - CAPACITY;
            incoming = CAPACITY;
            length = 0;
        }

        if (length + incoming > CAPACITY)
            dropOldest(length + incoming - CAPACITY);

        for (size_t i = 0; i < incoming; i++)
            buffer[length + i] = line[i];
        length += incoming;
        buffer[length] = '\0';
    }

    const char *c_str() const { return buffer; }
    size_t size() const { return length; }
    static constexpr size_t capacity() { return CAPACITY; }

private:
    char buffer[CAPACITY + 1];
    size_t length;

    // removes at least `bytes` from the start, cut at a line end if possible
    void dropOldest(size_t bytes)
    {
        size_t cut = bytes;
        while (cut < length && buffer[cut - 1] != '\n')
            cut++;
        if (cut > length)
            cut = length;

        for (size_t i = cut; i <= length; i++) // includes the terminating 0
            buffer[i - cut] = buffer[i];
        length -= cut;
    }
};
