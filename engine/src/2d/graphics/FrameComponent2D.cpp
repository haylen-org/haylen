#include "2d/graphics/FrameComponent2D.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/graphics/ComponentTextures.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics2d {

FrameComponent2D::FrameComponent2D(core::TypeRegistry& types, assets::Manager& manager, const graphics::Device& textureDevice) : ComponentType(types.add<Settings>()), assets(manager), device(textureDevice) {}

void FrameComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("FrameComponent2D");
    type.defaults();
    type.field<&Settings::texture>("texture", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::filter>("filter", {.flags = saved});
    type.field<&Settings::wrap>("wrap", {.flags = saved});
    type.field<&Settings::source>("source", {.flags = saved});
    type.field<&Settings::borders>("borders", {.flags = saved});
    type.field<&Settings::pieces>("pieces", {.flags = saved});
    type.field<&Settings::fill>("fill", {.flags = saved});
    type.field<&Settings::size>("size", {.flags = animated});
    type.field<&Settings::pivot>("pivot", {.flags = saved});
    type.field<&Settings::color>("color", {.flags = animated});
    type.field<&Settings::borderScale>("borderScale", {.flags = animated});
    type.field<&Settings::layer>("layer", {.flags = saved});
}

void FrameComponent2D::setTexture(const nodes::Component& component, const graphics::Texture& value) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setTexture(place.index, value);
}

std::vector<nodes::ComponentType::Asset> FrameComponent2D::getAssets(const core::Json& options) const {
    Settings settings;
    readOptions(&settings, options);
    return {{.path = settings.texture, .type = "texture", .options = graphics::ComponentTextures::writeOptions(settings.filter, settings.wrap)}};
}

std::unique_ptr<nodes::ComponentPool> FrameComponent2D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

FrameComponent2D::Pool::Pool(const FrameComponent2D& frameType) : DrawablePool2D(frameType), assets(frameType.assets), device(frameType.device) {}

void FrameComponent2D::Pool::add(const nodes::Node&) {
    entries.emplace_back();
}

void FrameComponent2D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void FrameComponent2D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const Settings& settings = entry.settings;
    if (!(settings.size.x >= 0.0F && settings.size.y >= 0.0F && settings.borderScale > 0.0F)) {
        throw std::invalid_argument("A frame component needs a size of at least 0 and a positive border scale.");
    }

    if (!settings.pieces.empty() && settings.pieces.size() != kPieces) {
        throw std::invalid_argument("The pieces of a frame component are nine rectangles, row by row from the top-left corner.");
    }

    graphics::ComponentTextures::resolve(assets, entry.slice.texture, settings.texture, settings.filter.value_or(device.getDefaultFilter()), settings.wrap);
    cut(entry);
}

// A frame without a texture cuts nothing and draws nothing.
void FrameComponent2D::Pool::cut(Entry& entry) {
    const Settings& settings = entry.settings;
    if (!entry.slice.texture.isValid()) {
        return;
    }

    NineSlice2D slice = settings.pieces.empty() ? cutBorders(entry.slice.texture, settings) : cutPieces(entry.slice.texture, settings);
    slice.fill = settings.fill;
    entry.slice = std::move(slice);
}

NineSlice2D FrameComponent2D::Pool::cutBorders(const graphics::Texture& texture, const Settings& settings) {
    const math::Rect2D source{settings.source.x, settings.source.y, settings.source.z, settings.source.w};
    const math::Insets borders{.left = settings.borders.x, .top = settings.borders.y, .right = settings.borders.z, .bottom = settings.borders.w};
    return NineSlice2D::fromBorders(texture, source, borders);
}

NineSlice2D FrameComponent2D::Pool::cutPieces(const graphics::Texture& texture, const Settings& settings) {
    std::array<math::Rect2D, kPieces> regions{};
    for (std::size_t piece = 0; piece < kPieces; ++piece) {
        const math::Vec4& region = settings.pieces[piece];
        regions[piece] = math::Rect2D{region.x, region.y, region.z, region.w};
    }

    return NineSlice2D::fromPieces(texture, regions);
}

void FrameComponent2D::Pool::copy(std::size_t index, const nodes::Node&) {
    Entry copied = entries[index];
    entries.push_back(std::move(copied));
}

void FrameComponent2D::Pool::run(nodes::Phase, const Batch&) {}

void FrameComponent2D::Pool::setTexture(std::size_t index, const graphics::Texture& value) {
    Entry& entry = entries[index];
    entry.slice.texture = value;
    graphics::ComponentTextures::describe(value, entry.settings.texture, entry.settings.filter, entry.settings.wrap);
    cut(entry);
}

std::optional<DrawablePool2D::Bounds> FrameComponent2D::Pool::getBounds(std::size_t index, const nodes2d::WorldState2D&) const {
    const Entry& entry = entries[index];
    if (!entry.slice.isValid()) {
        return std::nullopt;
    }

    const Settings& settings = entry.settings;
    const math::Rect2D area{-settings.pivot.x * settings.size.x, -settings.pivot.y * settings.size.y, settings.size.x, settings.size.y};
    return Bounds{.content = area, .drawn = area};
}

// The lowest pieces of the frame draw last in a canvas sorted by y, so the frame stands on its lower edge.
DrawablePool2D::Standing FrameComponent2D::Pool::getStanding(std::size_t index, const nodes2d::WorldState2D& world) const {
    const Settings& settings = entries[index].settings;
    const math::Vec2 bottom{(0.5F - settings.pivot.x) * settings.size.x, (1.0F - settings.pivot.y) * settings.size.y};
    return {.layer = settings.layer + world.layer, .depth = world.depth, .y = world.transform.apply(bottom).y + world.sortOffset};
}

// Every piece of the frame is a sprite turned with the node, so frames turn and scale like sprites.
void FrameComponent2D::Pool::draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) {
    const Entry& entry = entries[index];
    if (!entry.slice.isValid()) {
        return;
    }

    const Settings& settings = entry.settings;
    const math::Rect2D area{-settings.pivot.x * settings.size.x, -settings.pivot.y * settings.size.y, settings.size.x, settings.size.y};
    patches.clear();
    entry.slice.layout(area, settings.borderScale, patches);
    const nodes2d::NodePlacement2D placement = nodes2d::NodePlacement2D::of(world.transform);
    pieces.clear();
    for (const NineSlice2D::Patch& patch : patches) {
        pieces.push_back({.position = world.transform.apply(patch.area.getCenter()), .size = patch.area.getSize() * placement.scale, .source = patch.source, .rotation = placement.rotation, .color = settings.color * world.color});
    }

    renderer.drawBatch(entry.slice.texture, pieces, {.order = {.layer = settings.layer + world.layer, .depth = world.depth, .sortOffset = world.sortOffset}});
}

} // namespace haylen::graphics2d
