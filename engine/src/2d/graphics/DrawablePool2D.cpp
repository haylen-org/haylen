#include "haylen/2d/graphics/DrawablePool2D.hpp"

namespace haylen::graphics2d {

DrawablePool2D::Standing DrawablePool2D::getStanding(std::size_t, const nodes2d::WorldState2D& world) const {
    return {.layer = world.layer, .depth = world.depth, .y = world.transform.getTranslation().y + world.sortOffset};
}

void DrawablePool2D::flush(Renderer2D&) {}

} // namespace haylen::graphics2d
