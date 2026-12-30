#include "2d/graphics/DrawingPool2D.hpp"

#include <utility>

#include "2d/graphics/DrawLists2DService.hpp"
#include "2d/graphics/PlacedList2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"

namespace haylen::graphics2d {

DrawingPool2D::~DrawingPool2D() {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        drawings->leave(getValues(index));
    }
}

// The plugin may add and remove components of the type while it makes one, each of which joins and leaves both lists before the new one stands at the end of the values.
void DrawingPool2D::add(const nodes::Node& node) {
    const ComponentDrawings2D::MakingScope scope(*drawings);
    values->add(node);
    join();
}

void DrawingPool2D::copy(std::size_t index, const nodes::Node& node) {
    const ComponentDrawings2D::MakingScope scope(*drawings);
    values->copy(index, node);
    join();
}

void DrawingPool2D::join() {
    entries.push_back(drawings->join(getValues(entries.size())));
}

void DrawingPool2D::remove(std::size_t index) {
    drawings->leave(getValues(index));
    values->remove(index);
    std::swap(entries[index], entries.back());
    entries.pop_back();
}

std::optional<DrawablePool2D::Bounds> DrawingPool2D::getBounds(std::size_t index, const nodes2d::WorldState2D&) const {
    ComponentDrawings2D::Entry& entry = *entries[index];
    const ComponentDrawings2D::Drawing& drawing = entry.drawing;
    if (!drawing.list) {
        return Bounds{};
    }

    if (!drawing.drawn.isEmpty()) {
        return Bounds{.content = drawing.content, .drawn = drawing.drawn};
    }

    if (entry.measured != drawing.list->revision) {
        entry.painted = drawing.list->draws.getBounds();
        entry.measured = drawing.list->revision;
    }

    return Bounds{.content = drawing.content, .drawn = entry.painted};
}

DrawablePool2D::Standing DrawingPool2D::getStanding(std::size_t index, const nodes2d::WorldState2D& world) const {
    const DrawOrder2D& order = entries[index]->drawing.order;
    return {.layer = order.layer + world.layer, .depth = order.depth + world.depth, .y = world.transform.getTranslation().y + order.sortOffset + world.sortOffset};
}

void DrawingPool2D::draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) {
    const ComponentDrawings2D::Drawing& drawing = entries[index]->drawing;
    if (!drawing.list) {
        return;
    }

    DrawOrder2D order = drawing.order;
    order.layer += world.layer;
    order.depth += world.depth;
    order.sortOffset += world.sortOffset;
    PlacedList2D::draw(renderer, DrawLists2DService::getClosed(*drawing.list), world.transform, world.color, order);
}

} // namespace haylen::graphics2d
