#include "core/kernel/PluginsService.hpp"

#include <format>

#include "core/kernel/PluginScope.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

std::uint32_t PluginsService::getCount() noexcept {
    return scope == nullptr ? 0 : static_cast<std::uint32_t>(scope->getMembers().size());
}

PluginsClient::Info PluginsService::describe(std::uint32_t index) {
    if (index >= getCount()) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The plugin set has {} plugins, so it has no plugin at the place {}.", getCount(), index));
    }

    return scope->describe(scope->getMembers()[index]);
}

} // namespace haylen::core
