#pragma once
#include <stddef.h>

// A fixed-capacity buffer that keeps the newest N items, overwriting the oldest.
// No heap allocation: the storage lives wherever the RingBuffer itself lives.
template <typename T, size_t N>
class RingBuffer {
public:
    void push(const T& item) {
        items_[head_] = item;
        head_ = (head_ + 1) % N;
        if (size_ < N) size_++;
    }

    // i = 0 is the oldest item still held, size() - 1 the newest.
    const T& operator[](size_t i) const { return items_[(head_ + N - size_ + i) % N]; }

    size_t size() const { return size_; }
    bool full() const { return size_ == N; }
    void clear() { head_ = size_ = 0; }

private:
    T items_[N] = {};
    size_t head_ = 0;  // where the next push goes
    size_t size_ = 0;
};
