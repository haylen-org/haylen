#pragma once

#include <vector>

#include "2d/lighting/ShadowMap2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// Tells the light that the `light2d` components of a tree leave at a point, past its `occluder2d` components, through the same function as the lights that an app draws by hand. It reuses its lists, so asking again allocates nothing.
class NodeLights2D final {
  public:
    [[nodiscard]] math::Color illuminate(nodes2d::NodeTree2D& tree, math::Color ambient, math::Vec2 point, const Graphics2DPlugin::LightQuery& query);

  private:
    // Gathers the lights and the edges of the occluders of the nodes that show, in the order of the tree.
    void gather(nodes2d::NodeTree2D& tree, bool shadows);

    std::vector<lighting2d::Light2D> lights;
    std::vector<lighting2d::ShadowMap2D::Segment> segments;
};

} // namespace haylen::graphics2d
