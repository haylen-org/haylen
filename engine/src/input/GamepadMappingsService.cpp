#include "input/GamepadMappingsService.hpp"

#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/input/GamepadMappings.hpp"
#include "platform/ContractGamepads.hpp"

namespace haylen::input {

std::uint32_t GamepadMappingsService::add(const input::GamepadMappingsClient::Mapping& mapping, HaylenOwner owner) {
    const input::GamepadMappings::Mapping value{.vendor = mapping.vendor, .product = mapping.product, .labels = platform::ContractGamepads::read(mapping.labels)};
    core::Connection connection;
    try {
        connection = mappings.add(value, engine->getKernel().getLifetimes().toLifetime(owner));
    } catch (const std::invalid_argument& exception) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, exception.what());
    }

    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const std::uint32_t id = next++;
    added.emplace(id, std::move(connection));
    return id;
}

// A mapping that is gone already changes nothing, as the contract describes.
void GamepadMappingsService::remove(std::uint32_t mapping) noexcept {
    const auto found = added.find(mapping);
    if (found == added.end()) {
        return;
    }

    found->second.disconnect();
    added.erase(found);
}

} // namespace haylen::input
