#include "2d/graphics/SpriteComponent2D.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/graphics/ComponentTextures.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics2d {

SpriteComponent2D::SpriteComponent2D(core::TypeRegistry& types, assets::Manager& manager, const graphics::Device& textureDevice) : ComponentType(types.add<Settings>()), assets(manager), device(textureDevice) {}

void SpriteComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("SpriteComponent2D");
    type.defaults();
    type.field<&Settings::texture>("texture", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::filter>("filter", {.flags = saved});
    type.field<&Settings::wrap>("wrap", {.flags = saved});
    type.field<&Settings::source>("source", {.flags = saved});
    type.field<&Settings::position>("position", {.flags = animated});
    type.field<&Settings::size>("size", {.flags = animated});
    type.field<&Settings::scale>("scale", {.flags = animated});
    type.field<&Settings::pivot>("pivot", {.flags = saved});
    type.field<&Settings::rotation>("rotation", {.flags = animated, .unit = "radians"});
    type.field<&Settings::color>("color", {.flags = animated});
    type.field<&Settings::flash>("flash", {.flags = animated});
    type.field<&Settings::flipHorizontal>("flipHorizontal", {.flags = saved});
    type.field<&Settings::flipVertical>("flipVertical", {.flags = saved});
    type.field<&Settings::layer>("layer", {.flags = saved});
}

const Sprite2D& SpriteComponent2D::getSprite(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<Pool&>(place.pool).getSprite(place.index);
}

void SpriteComponent2D::setSprite(const nodes::Component& component, const Sprite2D& value) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setSprite(place.index, value);
}

std::vector<nodes::ComponentType::Asset> SpriteComponent2D::getAssets(const core::Json& options) const {
    Settings settings;
    readOptions(&settings, options);
    return {{.path = settings.texture, .type = "texture", .options = graphics::ComponentTextures::writeOptions(settings.filter, settings.wrap)}};
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 2D alone.
std::unique_ptr<nodes::ComponentPool> SpriteComponent2D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

SpriteComponent2D::Pool::Pool(const SpriteComponent2D& spriteType) : DrawablePool2D(spriteType), assets(spriteType.assets), device(spriteType.device) {}

void SpriteComponent2D::Pool::add(const nodes::Node&) {
    entries.emplace_back();
}

void SpriteComponent2D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void SpriteComponent2D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const Settings& settings = entry.settings;
    Sprite2D& sprite = entry.sprite;
    const graphics::Texture shown = sprite.texture;
    graphics::ComponentTextures::resolve(assets, sprite.texture, settings.texture, settings.filter.value_or(device.getDefaultFilter()), settings.wrap);
    const math::Rect2D source{settings.source.x, settings.source.y, settings.source.z, settings.source.w};

    // An outline belongs to the source of the frame that set it, so another source or texture draws its rectangle.
    if (sprite.texture != shown || sprite.source != source) {
        sprite.outline.reset();
    }

    sprite.source = source;
    sprite.position = settings.position;
    sprite.size = settings.size;
    sprite.scale = settings.scale;
    sprite.pivot = settings.pivot;
    sprite.rotation = settings.rotation;
    sprite.color = settings.color;
    sprite.flash = settings.flash;
    sprite.flip.horizontal = settings.flipHorizontal;
    sprite.flip.vertical = settings.flipVertical;
    sprite.order.layer = settings.layer;
}

// A clone shows the sprite of its source, with its texture made in code and what the settings do not describe.
void SpriteComponent2D::Pool::copy(std::size_t index, const nodes::Node&) {
    Entry copied = entries[index];
    entries.push_back(std::move(copied));
}

void SpriteComponent2D::Pool::run(nodes::Phase, const Batch&) {}

void SpriteComponent2D::Pool::setSprite(std::size_t index, const Sprite2D& value) {
    Entry& entry = entries[index];
    entry.sprite = value;
    describeSprite(value, entry.settings);
}

void SpriteComponent2D::Pool::describeSprite(const Sprite2D& sprite, Settings& settings) {
    graphics::ComponentTextures::describe(sprite.texture, settings.texture, settings.filter, settings.wrap);
    settings.source = {sprite.source.x, sprite.source.y, sprite.source.width, sprite.source.height};
    settings.position = sprite.position;
    settings.size = sprite.size;
    settings.scale = sprite.scale;
    settings.pivot = sprite.pivot;
    settings.rotation = sprite.rotation;
    settings.color = sprite.color;
    settings.flash = sprite.flash;
    settings.flipHorizontal = sprite.flip.horizontal;
    settings.flipVertical = sprite.flip.vertical;
    settings.layer = sprite.order.layer;
}

// A sprite without a texture draws nothing, so nothing of it is left out either. The outline and the glow of an effect reach past the pixels of the source by their size in texels.
std::optional<DrawablePool2D::Bounds> SpriteComponent2D::Pool::getBounds(std::size_t index, const nodes2d::WorldState2D&) const {
    const Sprite2D& sprite = entries[index].sprite;
    if (!sprite.texture.isValid()) {
        return std::nullopt;
    }

    const math::Vec2 source = sprite.source.isEmpty() ? sprite.texture.getSize() : sprite.source.getSize();
    const math::Vec2 size = sprite.size.isZero() ? source : sprite.size;
    const math::Rect2D quad{-sprite.pivot.x * size.x, -sprite.pivot.y * size.y, size.x, size.y};
    const math::Transform2D placed = math::Transform2D::compose(sprite.position, sprite.rotation, sprite.scale);
    const math::Rect2D content = getArea(placed, quad);
    const float texels = std::max(sprite.effect.outlineWidth, sprite.effect.glowSize);
    if (texels <= 0.0F) {
        return Bounds{.content = content, .drawn = content};
    }

    const math::Vec2 reach = size / source * texels;
    const math::Rect2D around{quad.x - reach.x, quad.y - reach.y, quad.width + reach.x * 2.0F, quad.height + reach.y * 2.0F};
    return Bounds{.content = content, .drawn = getArea(placed, around)};
}

DrawablePool2D::Standing SpriteComponent2D::Pool::getStanding(std::size_t index, const nodes2d::WorldState2D& world) const {
    const Sprite2D& sprite = entries[index].sprite;
    return {.layer = sprite.order.layer + world.layer, .depth = sprite.order.depth + world.depth, .y = world.transform.apply(sprite.position).y + sprite.order.sortOffset + world.sortOffset};
}

math::Rect2D SpriteComponent2D::Pool::getArea(const math::Transform2D& placed, const math::Rect2D& area) noexcept {
    const std::array<math::Vec2, 4> corners{placed.apply(area.getMin()), placed.apply({area.getRight(), area.y}), placed.apply(area.getMax()), placed.apply({area.x, area.getBottom()})};
    return math::Geometry2D::bounds(corners);
}

// Neighboring sprites of one texture and order gather into a run that draws as one batch, and a sprite with an effect or a part mask draws on its own after the run before it.
void SpriteComponent2D::Pool::draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) {
    const Sprite2D& sprite = entries[index].sprite;
    if (!sprite.texture.isValid()) {
        return;
    }

    const nodes2d::NodePlacement2D placement = nodes2d::NodePlacement2D::of(world.transform * math::Transform2D::compose(sprite.position, sprite.rotation, sprite.scale));
    DrawOrder2D order = sprite.order;
    order.layer += world.layer;
    order.depth += world.depth;
    order.sortOffset += world.sortOffset;
    if (sprite.effect.isActive() || order.partMask.isValid() || sprite.outline) {
        flush(renderer);
        Sprite2D placed = sprite;
        placed.position = placement.position;
        placed.rotation = placement.rotation;
        placed.scale = placement.scale;
        placed.color = sprite.color * world.color;
        placed.order = order;
        renderer.draw(placed);
        return;
    }

    if (!runSprites.empty() && (!(runTexture == sprite.texture) || !(runOrder == order))) {
        flush(renderer);
    }

    const math::Rect2D source = sprite.source.isEmpty() ? math::Rect2D{0.0F, 0.0F, sprite.texture.getSize().x, sprite.texture.getSize().y} : sprite.source;
    runTexture = sprite.texture;
    runOrder = order;
    runSprites.push_back({.position = placement.position, .size = (sprite.size.isZero() ? source.getSize() : sprite.size) * placement.scale, .source = source, .pivot = sprite.pivot, .rotation = placement.rotation, .tilt = sprite.tilt, .color = sprite.color * world.color, .flash = sprite.flash, .flip = sprite.flip});
}

// The run lets go of its texture and order as it draws, so a texture that the app drops is not held until the next draw.
void SpriteComponent2D::Pool::flush(Renderer2D& renderer) {
    if (!runSprites.empty()) {
        renderer.drawBatch(runTexture, runSprites, {.order = runOrder});
        runSprites.clear();
    }

    runTexture = {};
    runOrder = {};
}

} // namespace haylen::graphics2d
