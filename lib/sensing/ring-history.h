#pragma once

#include <stddef.h>

/*
Fixed-size history of the newest N values (no heap, no Arduino).
at(0) is the oldest stored value, at(size() - 1) the newest.
*/
template <typename T, size_t N>
class RingHistory
{
public:
    void push(const T &value)
    {
        items[next] = value;
        next = (next + 1) % N;
        if (count < N)
            count++;
    }

    void clear()
    {
        next = 0;
        count = 0;
    }

    size_t size() const { return count; }
    static constexpr size_t capacity() { return N; }

    // oldest first; i must be < size()
    const T &at(size_t i) const
    {
        const size_t oldest = (next + N - count) % N;
        return items[(oldest + i) % N];
    }

private:
    T items[N];
    size_t next = 0;
    size_t count = 0;
};
