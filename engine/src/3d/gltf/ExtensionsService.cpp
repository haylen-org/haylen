#include "3d/gltf/ExtensionsService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>

#include "3d/gltf/ContractExtensionReader.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::gltf {

void ExtensionsService::stop() noexcept {
    for (auto& [id, connection] : added) {
        connection.disconnect();
    }

    added.clear();
    lifetimes = nullptr;
}

HaylenHandle ExtensionsService::add(std::string_view name, ExtensionReaderClient reader, HaylenOwner owner) {
    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const std::shared_ptr<const ExtensionReader> contracted = reader.isPresent() ? std::make_shared<ContractExtensionReader>(reader) : nullptr;
    try {
        const HaylenHandle id = next++;
        added.emplace(id, extensions.add(std::string(name), lifetime, contracted));
        return id;
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void ExtensionsService::remove(HaylenHandle extension) {
    const auto found = added.find(extension);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The glTF extension {} was removed or never added.", extension));
    }

    found->second.disconnect();
    added.erase(found);
}

} // namespace haylen::gltf
