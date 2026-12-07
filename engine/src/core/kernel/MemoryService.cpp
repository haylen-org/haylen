#include "core/kernel/MemoryService.hpp"

#include <algorithm>
#include <format>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Names.hpp"

namespace haylen::core {

// A category that does not fit in memory loses the count, since a function without errors cannot answer the failure.
void MemoryService::track(HaylenName category, std::int64_t bytes) noexcept {
    try {
        const std::scoped_lock lock(mutex);
        MemoryClient::Usage& usage = usages[category];
        usage.bytes += bytes;
        usage.peak = std::max(usage.peak, usage.bytes);
    } catch (...) {
        return;
    }
}

MemoryClient::Usage MemoryService::getUsage(HaylenName category) {
    const std::scoped_lock lock(mutex);
    const auto found = usages.find(category);
    if (found == usages.end()) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No plugin counted memory under the category \"{}\".", Names::getText(category)));
    }

    return found->second;
}

} // namespace haylen::core
