#include "3d/graphics/GuiPanels3DService.hpp"

#include <optional>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "haylen/ui/Surface.hpp"

namespace haylen::graphics3d {

void GuiPanels3DService::start(core::Engine& owner, ui::SurfacesClient uiSurfaces) noexcept {
    engine = &owner;
    surfaces = uiSurfaces;
}

HaylenHandle GuiPanels3DService::getSurface(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) {
    const std::shared_ptr<ui::Surface> surface = find(tree, node)->getSurface();
    return surfaces.fromInstance({.type = engine->getTypes().get<ui::Surface>().getId(), .pointer = surface.get()}, owner);
}

GuiPanels3DClient::Hit GuiPanels3DService::findPoint(std::uint64_t tree, std::uint64_t node, math::Vec3 origin, math::Vec3 direction) {
    const std::optional<math::Vec2> point = find(tree, node)->findPoint({origin, direction});
    return {.hit = point.has_value(), .point = point.value_or(math::Vec2{})};
}

math::Vec3 GuiPanels3DService::getWorldPoint(std::uint64_t tree, std::uint64_t node, math::Vec2 point) {
    return find(tree, node)->getWorldPoint(point);
}

std::shared_ptr<GuiPanel3D> GuiPanels3DService::find(std::uint64_t tree, std::uint64_t node) const {
    const std::shared_ptr<const nodes::ComponentType> type = plugin.getGuiPanelType();
    if (!type) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The app leaves out the plugin \"haylen.ui\", which draws the GUIs of panels. Keep it in the \"engine\" section of \"haylen.json\".");
    }

    return plugin.getGuiPanel(nodes::NodeKeys::requireComponent(*engine, tree, node, type));
}

} // namespace haylen::graphics3d
