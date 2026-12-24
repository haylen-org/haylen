#include "2d/graphics/Lighting2DService.hpp"

#include <memory>

#include "2d/graphics/ContractLights2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/nodes/NodeKeys2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"

namespace haylen::graphics2d {

math::Color Lighting2DService::illuminate(std::uint64_t tree, math::Vec2 point, const lighting2d::Lighting2DClient::Query& query) {
    const std::shared_ptr<nodes2d::NodeTree2D> lit = nodes2d::NodeKeys2D::requireTree(*engine, tree);
    const std::uint8_t lightMask = ContractLights2D::toLightMask(query.lightMask, "light mask");
    return plugin.illuminate(*lit, query.ambient, point, {.lightMask = lightMask, .layer = query.layer, .shadows = query.shadows});
}

} // namespace haylen::graphics2d
