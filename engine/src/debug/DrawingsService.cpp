#include "debug/DrawingsService.hpp"

#include <format>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DebugPlugin.hpp"

namespace haylen::debug {

HaylenHandle DrawingsService::add(std::string_view name, DrawerClient drawer, HaylenOwner owner) {
    if (name.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A debug drawing needs a name, such as \"physics2d\".");
    }

    // clang-format off
    core::Connection connection = plugin.addDrawer(std::string(name), [drawer](const DebugDrawClient& target) {
        drawer.draw(target);
    }, engine->getKernel().getLifetimes().toLifetime(owner));
    // clang-format on

    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const HaylenHandle id = next++;
    added.emplace(id, std::move(connection));
    return id;
}

void DrawingsService::remove(HaylenHandle drawer) {
    const auto found = added.find(drawer);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The drawer {} of the debug drawings was removed or its owner ended.", drawer));
    }

    found->second.disconnect();
    added.erase(found);
}

void DrawingsService::enable(std::string_view name) noexcept {
    plugin.setDrawing(name, true);
}

void DrawingsService::disable(std::string_view name) noexcept {
    plugin.setDrawing(name, false);
}

bool DrawingsService::isEnabled(std::string_view name) noexcept {
    return plugin.isDrawing(name);
}

void DrawingsService::toggle() noexcept {
    plugin.toggleDrawings();
}

} // namespace haylen::debug
