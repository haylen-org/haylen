#include "haylen/2d/graphics/NodeDrawer2D.hpp"

#include <array>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/2d/graphics/DrawablePool2D.hpp"
#include "haylen/2d/graphics/LitPool2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/ViewedPool2D.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::graphics2d {

NodeDrawer2D::Result NodeDrawer2D::draw(Renderer2D& renderer, nodes2d::NodeTree2D& tree) {
    tree.update();
    gatherColumns(tree, renderer.isCanvasLit());
    showViewed(renderer, tree);

    // A light reaches past the clip that a draw stays in, so the lights of the tree take the whole canvas.
    const math::Rect2D canvas = renderer.getCanvasBounds();
    const math::Rect2D view = renderer.getDrawBounds();
    const std::span<const std::uint32_t> order = tree.getOrder();
    const std::span<const std::uint32_t> ends = tree.getSubtreeEnds();
    Result result;
    DrawablePool2D* current = nullptr;

    std::size_t place = 0;
    while (place < order.size()) {
        const std::uint32_t index = order[place];
        const nodes2d::WorldState2D& world = tree.getWorldState(index);
        if (!world.visible) {
            place = ends[place];
            continue;
        }

        ++place;
        drawLit(renderer, index, world, canvas, result);

        // A node holds at most one drawable, so the first column that holds the node is the one.
        DrawablePool2D* pool = nullptr;
        std::size_t component = 0;
        for (const Column& column : columns) {
            if (index < column.indices.size() && column.indices[index] != nodes::ComponentStore::kAbsent) {
                pool = column.pool;
                component = column.indices[index];
                break;
            }
        }

        if (pool == nullptr) {
            continue;
        }

        const std::optional<DrawablePool2D::Bounds> local = pool->getBounds(component, world);
        if (local) {
            const math::Rect2D& area = local->drawn;
            const std::array<math::Vec2, 4> corners{world.transform.apply(area.getMin()), world.transform.apply({area.getRight(), area.y}), world.transform.apply(area.getMax()), world.transform.apply({area.x, area.getBottom()})};
            if (!math::Geometry2D::bounds(corners).intersects(view)) {
                ++result.culled;
                continue;
            }
        }

        if (pool != current) {
            if (current != nullptr) {
                current->flush(renderer);
            }

            current = pool;
        }

        pool->draw(renderer, component, world);
        ++result.drawn;
        if (local && !local->content.isEmpty() && renderer.isPicking()) {
            offerPick(renderer, tree, index, local->content);
        }
    }

    if (current != nullptr) {
        current->flush(renderer);
    }

    return result;
}

// Only a tree with a type that follows the screen asks where the canvas shows.
void NodeDrawer2D::showViewed(const Renderer2D& renderer, nodes2d::NodeTree2D& tree) {
    std::optional<Renderer2D::ScreenPlacement> placement;
    nodes::ComponentStore& store = tree.getComponents();
    for (std::size_t place = 0; place < store.getColumnCount(); ++place) {
        auto* pool = dynamic_cast<ViewedPool2D*>(&store.getColumn(place).pool);
        if (pool == nullptr) {
            continue;
        }

        placement = placement ? placement : renderer.getScreenPlacement();
        if (!placement) {
            return;
        }

        pool->see(*placement);
    }
}

// The lights and occluders of a canvas keep lists of their own beside the draws, so they join them without breaking a batch.
void NodeDrawer2D::drawLit(Renderer2D& renderer, std::uint32_t index, const nodes2d::WorldState2D& world, const math::Rect2D& view, Result& result) const {
    for (const LitColumn& column : litColumns) {
        if (index >= column.indices.size() || column.indices[index] == nodes::ComponentStore::kAbsent) {
            continue;
        }

        ++(column.pool->draw(renderer, column.indices[index], world, view) ? result.drawn : result.culled);
    }
}

void NodeDrawer2D::gatherColumns(nodes2d::NodeTree2D& tree, bool lit) {
    columns.clear();
    litColumns.clear();
    nodes::ComponentStore& store = tree.getComponents();
    for (std::size_t place = 0; place < store.getColumnCount(); ++place) {
        const nodes::ComponentStore::Column column = store.getColumn(place);
        if (column.pool.getType().getGroup() != DrawablePool2D::kGroup) {
            if (auto* pool = lit ? dynamic_cast<LitPool2D*>(&column.pool) : nullptr) {
                litColumns.push_back({.pool = pool, .indices = column.indices});
            }

            continue;
        }

        auto* pool = dynamic_cast<DrawablePool2D*>(&column.pool);
        if (pool == nullptr) {
            throw std::logic_error("The \"" + std::string(column.pool.getType().getName()) + "\" component type is in the group of what 2D nodes draw, so its pool must derive from the drawable pool of 2D.");
        }

        columns.push_back({.pool = pool, .indices = column.indices});
    }
}

// The outline follows the content of the component through the world transform, so a pick lands on the sprite or the text itself and never on its glow or its shadow.
void NodeDrawer2D::offerPick(Renderer2D& renderer, const nodes2d::NodeTree2D& tree, std::uint32_t index, const math::Rect2D& content) {
    const nodes2d::Node2D node = tree.getNodeAt(index);
    const nodes2d::WorldState2D& world = tree.getWorldState(index);
    const nodes2d::Node2D parent = node.getParent();
    debug::Picking::Placement placement{.position = node.getPosition(), .rotation = node.getRotation(), .scale = node.getScale()};
    placement.frame = parent.isValid() ? tree.getWorldState(parent.getIndex()).transform : math::Transform2D::identity();
    placement.outline = {world.transform.apply(content.getMin()), world.transform.apply({content.getRight(), content.y}), world.transform.apply(content.getMax()), world.transform.apply({content.x, content.getBottom()})};
    renderer.offerPick({.owner = reinterpret_cast<std::uintptr_t>(&tree), .item = node.getKey()}, placement, world.layer);
}

} // namespace haylen::graphics2d
