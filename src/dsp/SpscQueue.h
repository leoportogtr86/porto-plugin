#pragma once
#include <array>
#include <atomic>
#include <cstddef>

namespace porto::dsp {
// Exactly one producer and one consumer. No reset while either is running.
template<class T, std::size_t Capacity> class SpscQueue {
    static_assert(Capacity > 1);
    static_assert(std::atomic<std::size_t>::is_always_lock_free);
public:
    bool push(const T& item) noexcept {
        const auto write = write_.load(std::memory_order_relaxed);
        const auto next = (write + 1) % Capacity;
        if (next == read_.load(std::memory_order_acquire)) return false;
        data_[write] = item;
        write_.store(next, std::memory_order_release); return true;
    }
    bool pop(T& item) noexcept {
        const auto read = read_.load(std::memory_order_relaxed);
        if (read == write_.load(std::memory_order_acquire)) return false;
        item = data_[read];
        read_.store((read + 1) % Capacity, std::memory_order_release); return true;
    }
private:
    std::array<T, Capacity> data_{};
    std::atomic<std::size_t> write_{0}, read_{0};
};
}
