#pragma once

#include <array>
#include <atomic>
#include <cstddef>

// 单生产者、单消费者。队列满时丢弃诊断，不阻塞输入线程。
template<class Record, std::size_t Capacity>
class ClockDiagnosticQueue {
    static_assert(Capacity > 0, "诊断队列至少容纳一条记录");
public:
    bool push(const Record& record) noexcept {
        const auto write = writeIndex.load(std::memory_order_relaxed);
        const auto next = (write + 1) % slots.size();
        if (next == readIndex.load(std::memory_order_acquire)) {
            dropped.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
        slots[write] = record;
        writeIndex.store(next, std::memory_order_release);
        return true;
    }

    bool pop(Record& record) noexcept {
        const auto read = readIndex.load(std::memory_order_relaxed);
        if (read == writeIndex.load(std::memory_order_acquire)) return false;
        record = slots[read];
        readIndex.store((read + 1) % slots.size(), std::memory_order_release);
        return true;
    }

    unsigned takeDropped() noexcept { return dropped.exchange(0, std::memory_order_relaxed); }

private:
    std::array<Record, Capacity + 1> slots{};
    std::atomic<std::size_t> readIndex{0}, writeIndex{0};
    std::atomic<unsigned> dropped{0};
};
