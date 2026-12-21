#include "debug/WindowsService.hpp"

#include <format>
#include <memory>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "debug/ContractWindow.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/debug/DebugPlugin.hpp"

namespace haylen::debug {

HaylenHandle WindowsService::add(WindowClient window, HaylenOwner owner) {
    if (!window.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A window of the debug tools needs the object that describes it.");
    }

    core::Connection connection = plugin.addWindow(std::make_shared<ContractWindow>(window), engine->getKernel().getLifetimes().toLifetime(owner));
    return handles.add(std::move(connection));
}

void WindowsService::remove(HaylenHandle window) {
    handles.remove(window, std::format("The window {} of the debug tools", window));
}

} // namespace haylen::debug
