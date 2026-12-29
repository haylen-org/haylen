#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

class DrawablePool2D;
class LitPool2D;
class Renderer2D;

// Draws the components of the 2D nodes of a tree whose pools derive from `DrawablePool2D`, in the order of the tree, parents before their children and siblings in their order. A hidden or disabled node skips its subtree, and a component that draws nothing inside the area the canvas shows is left out. In a lit canvas it also draws the components whose pools derive from `LitPool2D`, the lights and the occluders of the nodes, in the same order. While the renderer picks, every component it draws with bounds offers its content, tagged by the address of the tree and the key of the node, with the local position, rotation and scale of the node in the space of its parent. The pools that derive from `ViewedPool2D` hear where a canvas of the screen shows the tree. Drawing a tree that draws what it drew before allocates nothing.
class NodeDrawer2D final {
  public:
    // The components a draw drew and left out.
    struct Result {
        std::size_t drawn = 0;
        std::size_t culled = 0;
    };

    // Brings the world state of the tree up to date and draws it into the open canvas. Throws `std::logic_error` for a type of the group of drawables whose pool does not derive from `DrawablePool2D`.
    Result draw(Renderer2D& renderer, nodes2d::NodeTree2D& tree);

  private:
    // The drawables of one type of the tree: the pool, and the index of the component of each node by the index of the node.
    struct Column {
        DrawablePool2D* pool = nullptr;
        std::span<const std::uint32_t> indices{};
    };

    // The components of one type that takes part in the light of a lit canvas, in the same form.
    struct LitColumn {
        LitPool2D* pool = nullptr;
        std::span<const std::uint32_t> indices{};
    };

    void gatherColumns(nodes2d::NodeTree2D& tree, bool lit);
    static void showViewed(const Renderer2D& renderer, nodes2d::NodeTree2D& tree);
    void drawLit(Renderer2D& renderer, std::uint32_t index, const nodes2d::WorldState2D& world, const math::Rect2D& view, Result& result) const;
    static void offerPick(Renderer2D& renderer, const nodes2d::NodeTree2D& tree, std::uint32_t index, const math::Rect2D& content);

    std::vector<Column> columns;
    std::vector<LitColumn> litColumns;
};

} // namespace haylen::graphics2d
