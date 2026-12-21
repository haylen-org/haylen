#include "debug/ConnectionHandles.hpp"

#include <format>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::debug {

// The entries whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle ConnectionHandles::add(core::Connection connection) {
    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const HaylenHandle handle = next++;
    added.emplace(handle, std::move(connection));
    return handle;
}

void ConnectionHandles::remove(HaylenHandle handle, std::string_view subject) {
    const auto found = added.find(handle);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("{} was removed or its owner ended.", subject));
    }

    found->second.disconnect();
    added.erase(found);
}

} // namespace haylen::debug
