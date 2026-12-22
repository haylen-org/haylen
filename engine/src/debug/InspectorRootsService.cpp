#include "debug/InspectorRootsService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "debug/ContractInspectorRoot.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/debug/DebugPlugin.hpp"

namespace haylen::debug {

HaylenHandle InspectorRootsService::add(std::string_view name, InspectorRootClient root, HaylenOwner owner) {
    if (!root.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The root \"{}\" of the inspector needs the object that lists its values.", name));
    }

    try {
        auto adapter = std::make_shared<ContractInspectorRoot>(std::string(name), root);
        return handles.add(plugin.getInspector().addRoot(std::string(name), std::move(adapter), engine->getKernel().getLifetimes().toLifetime(owner)));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void InspectorRootsService::remove(HaylenHandle root) {
    handles.remove(root, std::format("The root {} of the inspector", root));
}

} // namespace haylen::debug
