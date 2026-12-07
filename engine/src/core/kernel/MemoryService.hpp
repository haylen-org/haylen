#pragma once

#include <mutex>
#include <unordered_map>

#include "haylen/core/MemoryProvider.hpp"

namespace haylen::core {

// The provider of `haylen.core.Memory`, which counts the memory that plugins allocate themselves by category, from any thread.
class MemoryService final : public MemoryProvider {
  public:
    void track(HaylenName category, std::int64_t bytes) noexcept override;
    [[nodiscard]] MemoryClient::Usage getUsage(HaylenName category) override;

  private:
    std::mutex mutex;
    std::unordered_map<HaylenName, MemoryClient::Usage> usages;
};

} // namespace haylen::core
