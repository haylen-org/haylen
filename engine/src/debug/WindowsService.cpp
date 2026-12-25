#include "debug/WindowsService.hpp"

#include <format>
#include <memory>
#include <utility>

#include "debug/ContractWindow.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/debug/DebugPlugin.hpp"

namespace haylen::debug {

HaylenHandle WindowsService::add(WindowClient window, HaylenOwner owner) {
    core::Connection connection = plugin.addWindow(std::make_shared<ContractWindow>(window), core::Owners(engine->getKernel()).toLifetime(owner));
    return handles.add(std::move(connection));
}

void WindowsService::remove(HaylenHandle window) {
    handles.remove(window, std::format("The window {} of the debug tools", window));
}

} // namespace haylen::debug
