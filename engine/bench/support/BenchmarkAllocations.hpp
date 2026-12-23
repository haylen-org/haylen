#pragma once

#include <cstddef>
#include <cstdint>

namespace haylen::bench {

// Counts the allocations of the C++ allocation functions on the thread that a benchmark measures, which its source replaces in every program that links it.
class BenchmarkAllocations final {
  public:
    BenchmarkAllocations() = delete;

    // Starts a count from zero, or goes on with the last one, until `pause`.
    static void reset() noexcept;
    static void resume() noexcept;
    static void pause() noexcept;

    [[nodiscard]] static std::uint64_t getCount() noexcept;
    [[nodiscard]] static std::uint64_t getBytes() noexcept;

    static void record(std::size_t size) noexcept;

  private:
    static thread_local bool counting;
    static thread_local std::uint64_t count;
    static thread_local std::uint64_t bytes;
};

} // namespace haylen::bench
