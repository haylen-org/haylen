#pragma once

#include <atomic>
#include <cstdint>

namespace haylen::particles {

// The keys by which the modules of plugins tell the emitters of both dimensions apart. No two emitters of a process take one key.
class EmitterKeys final {
  public:
    EmitterKeys() = delete;

    [[nodiscard]] static std::uint64_t next() noexcept {
        return nextKey.fetch_add(1, std::memory_order_relaxed);
    }

  private:
    static inline std::atomic<std::uint64_t> nextKey{1};
};

} // namespace haylen::particles
