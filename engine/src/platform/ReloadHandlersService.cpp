#include "platform/ReloadHandlersService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/io/PackageWatcher.hpp"

namespace haylen::platform {

HaylenHandle ReloadHandlersService::add(std::string_view folder, std::string_view extension, ReloadHandlerClient handler, HaylenOwner owner) {
    if (!handler.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A handler of hot reload needs the object that reloads its files.");
    }

    try {
        io::PackageWatcher::Rule rule{.folder = std::string(folder), .extension = std::string(extension)};
        auto adapter = std::make_shared<ContractHandler>(handler);
        return handles.add(plugin.addHandler(std::move(rule), std::move(adapter), engine->getKernel().getLifetimes().toLifetime(owner)));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ReloadHandlersService::remove(HaylenHandle handler) {
    handles.remove(handler, std::format("The handler {} of hot reload", handler));
}

// A change that the contract does not name rejects the file, since the handler cannot tell what it did.
ReloadHandlersService::ContractHandler::Result ReloadHandlersService::ContractHandler::reload(core::Engine&, const std::string& path) {
    const ReloadHandlerClient::Result answer = client.reload(path);
    std::string reason(answer.reason);
    switch (answer.change) {
    case ReloadHandlerClient::Change::InPlace:
        return {.change = HotReloadPlugin::Change::InPlace, .reason = std::move(reason)};
    case ReloadHandlerClient::Change::NextLoad:
        return {.change = HotReloadPlugin::Change::NextLoad, .reason = std::move(reason)};
    case ReloadHandlerClient::Change::Restart:
        return {.change = HotReloadPlugin::Change::Restart, .reason = std::move(reason)};
    }

    throw std::runtime_error(std::format("The handler of hot reload of a plugin answered a change that hot reload does not know for \"{}\". Answer \"inPlace\", \"nextLoad\" or \"restart\".", path));
}

} // namespace haylen::platform
