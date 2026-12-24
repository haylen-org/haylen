#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include "haylen/2d/nodes/WorldState2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/nodes/ComponentPool.hpp"

namespace haylen::graphics2d {

class Renderer2D;

// The pool of a component type that 2D nodes draw, such as a sprite, text, a frame or particles, which `NodeDrawer2D` draws in the order of the tree. A type whose pool derives from it names the group `kGroup`, so a node holds one of them, and the built-in types and the types of plugins draw alike.
class DrawablePool2D : public nodes::ComponentPool {
  public:
    // The group of the types of what 2D nodes draw.
    static constexpr std::string_view kGroup = "drawable2d";

    // The areas of a component around its node, in the space of the node: its content, such as the quad of a sprite, which picking takes, and all that it draws, with the glow, the outline and the shadow that reach past the content.
    struct Bounds {
        math::Rect2D content{};
        math::Rect2D drawn{};
    };

    using nodes::ComponentPool::ComponentPool;

    // The areas of the component at the index at the world state of its node, which the drawer leaves out when all that it draws lies outside the view, or nothing for a component that the drawer never leaves out, such as particles that fly away from their node.
    [[nodiscard]] virtual std::optional<Bounds> getBounds(std::size_t index, const nodes2d::WorldState2D& world) const = 0;

    // Draws the component at the index into the open canvas at the world state of its node. A pool may gather draws, such as neighbouring sprites of one texture into one batch, until `flush`.
    virtual void draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) = 0;

    // Draws what the pool gathered, which the drawer calls before a component of another pool draws and at the end of the tree. The default gathers nothing.
    virtual void flush(Renderer2D& renderer);
};

} // namespace haylen::graphics2d
