#include "core/ConnectionHandles.hpp"

#include <format>
#include <optional>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// The entries whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle ConnectionHandles::add(core::Connection connection) {
    added.removeIf([](const core::Connection& entry) { return !entry.isConnected(); });
    return added.add(std::move(connection));
}

void ConnectionHandles::remove(HaylenHandle handle, std::string_view subject) {
    std::optional<core::Connection> removed = added.remove(handle);
    if (!removed || !removed->isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("{} was removed or its owner ended.", subject));
    }

    removed->disconnect();
}

} // namespace haylen::core
