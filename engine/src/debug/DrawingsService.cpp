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

    return handles.add(std::move(connection));
}

void DrawingsService::remove(HaylenHandle drawer) {
    handles.remove(drawer, std::format("The drawer {} of the debug drawings", drawer));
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

void DrawingsService::draw(DebugDrawClient target) {
    plugin.draw(target);
}

void DrawingsService::drawLabel(math::Vec2 position, std::string_view text, float size, math::Color color) noexcept {
    plugin.addLabel(position, text, size, color);
}

} // namespace haylen::debug
