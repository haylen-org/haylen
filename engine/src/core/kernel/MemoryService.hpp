#pragma once

#include <mutex>
#include <unordered_map>
#include <vector>

#include "haylen/core/MemoryProvider.hpp"

namespace haylen::core {

// The provider of `haylen.core.Memory`, which counts the memory that plugins allocate themselves by category, from any thread.
class MemoryService final : public MemoryProvider {
  public:
    void track(HaylenName category, std::int64_t bytes) noexcept override;
    [[nodiscard]] MemoryClient::Usage getUsage(HaylenName category) override;
    void listUsages(HaylenSink sink) noexcept override;

  private:
    std::mutex mutex;
    std::unordered_map<HaylenName, MemoryClient::Usage> usages;

    // The categories that a listing copied, which the sink receives once the lock of the counts is released, so a sink that counts memory itself never waits for the listing.
    std::mutex listing;
    std::vector<MemoryClient::Category> listed;
};

} // namespace haylen::core
