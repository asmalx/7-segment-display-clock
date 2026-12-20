#pragma once

#include <stddef.h>
#include <string.h>

/*
Keeps the newest log lines in a fixed buffer (no heap, no Arduino).

When a new line does not fit, the oldest complete lines are dropped.
A line longer than the whole buffer keeps only its end.
*/
template <size_t CAPACITY>
class LogHistory
{
public:
    void append(const char *line)
    {
        size_t incoming = strlen(line);

        if (incoming >= CAPACITY)
        {
            // keep only the end of a line that is too long
            line += incoming - CAPACITY;
            incoming = CAPACITY;
            length = 0;
        }

        if (length + incoming > CAPACITY)
            dropOldest(length + incoming - CAPACITY);

        memcpy(buffer + length, line, incoming);
        length += incoming;
        buffer[length] = '\0';
    }

    const char *c_str() const { return buffer; }
    size_t size() const { return length; }

private:
    char buffer[CAPACITY + 1] = "";
    size_t length = 0;

    // removes at least `bytes` from the start, cut at a line end if possible
    void dropOldest(size_t bytes)
    {
        size_t cut = bytes; // <= length: a line is never longer than CAPACITY
        while (cut < length && buffer[cut - 1] != '\n')
            cut++;

        memmove(buffer, buffer + cut, length - cut + 1); // with the terminating 0
        length -= cut;
    }
};
