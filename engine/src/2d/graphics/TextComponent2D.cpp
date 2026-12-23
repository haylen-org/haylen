#include "2d/graphics/TextComponent2D.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/Placement2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace haylen::graphics2d {

TextComponent2D::TextComponent2D(core::TypeRegistry& types, core::Engine& owner) : ComponentType(types.add<Settings>()), engine(owner) {}

void TextComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("TextComponent2D");
    type.defaults();
    type.field<&Settings::font>("font", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::text>("text", {.flags = saved});
    type.field<&Settings::size>("size", {.flags = animated});
    type.field<&Settings::color>("color", {.flags = animated});
    type.field<&Settings::outlineWidth>("outlineWidth", {.flags = animated});
    type.field<&Settings::outlineColor>("outlineColor", {.flags = animated});
    type.field<&Settings::shadowOffset>("shadowOffset", {.flags = animated});
    type.field<&Settings::shadowColor>("shadowColor", {.flags = animated});
    type.field<&Settings::shadowBlur>("shadowBlur", {.flags = animated});
    type.field<&Settings::align>("align", {.flags = saved});
    type.field<&Settings::maxWidth>("maxWidth", {.flags = saved});
    type.field<&Settings::maxHeight>("maxHeight", {.flags = saved});
    type.field<&Settings::minScale>("minScale", {.flags = saved});
    type.field<&Settings::wrap>("wrap", {.flags = saved});
    type.field<&Settings::lineSpacing>("lineSpacing", {.flags = saved});
    type.field<&Settings::lineHeight>("lineHeight", {.flags = saved});
    type.field<&Settings::anchor>("anchor", {.flags = saved});
    type.field<&Settings::layer>("layer", {.flags = saved});
}

void TextComponent2D::setFont(const nodes::Component& component, std::shared_ptr<text::Font> value) {
    if (!value) {
        throw std::invalid_argument("A text component needs a font.");
    }

    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setFont(place.index, std::move(value));
}

std::unique_ptr<nodes::ComponentPool> TextComponent2D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this, engine);
}

TextComponent2D::Pool::Pool(const TextComponent2D& textType, core::Engine& owner) : DrawablePool2D(textType), engine(owner) {}

void TextComponent2D::Pool::add(const nodes::Node&) {
    entries.emplace_back();
}

void TextComponent2D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

// A font made in code stays while the path of the font stays empty.
void TextComponent2D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const Settings& settings = entry.settings;
    if (!entry.font || settings.font != entry.fontPath) {
        entry.followsDefault = settings.font.empty();
        entry.font = entry.followsDefault ? engine.getService<text::FontLibrary>().getDefaultFont() : engine.getAssets().load<std::shared_ptr<text::Font>>("font", settings.font);
        entry.fontPath = settings.font;
    }

    text::Style& style = entry.style;
    style.size = settings.size;
    style.color = settings.color;
    style.outlineWidth = settings.outlineWidth;
    style.outlineColor = settings.outlineColor;
    style.shadowOffset = settings.shadowOffset;
    style.shadowColor = settings.shadowColor;
    style.shadowBlur = settings.shadowBlur;
    style.align = settings.align;
    style.maxWidth = settings.maxWidth;
    style.maxHeight = settings.maxHeight;
    style.minScale = settings.minScale;
    style.wrap = settings.wrap;
    style.lineSpacing = settings.lineSpacing;
    style.lineHeight = settings.lineHeight;
    style.anchor = settings.anchor;
    measure(entry);
}

// The bounds reach as far as the outline and the shadow, so a text whose shadow is still in view draws. The offset of the shadow counts on every side, since it stays on the screen while the node turns.
void TextComponent2D::Pool::measure(Entry& entry) {
    entry.fontRevision = entry.font->getRevision();
    const math::Vec2 block = entry.font->measure(entry.settings.text, entry.style);
    const math::Vec2 anchor = entry.style.anchor;
    const text::Style& style = entry.style;
    const float shadow = style.shadowColor.a > 0.0F ? style.shadowOffset.getLength() + style.shadowBlur : 0.0F;
    entry.bounds = math::Rect2D{-anchor.x * block.x, -anchor.y * block.y, block.x, block.y}.expanded(style.outlineWidth + shadow);
}

void TextComponent2D::Pool::refresh(Entry& entry) {
    std::shared_ptr<text::Font> current = entry.followsDefault ? engine.getService<text::FontLibrary>().getDefaultFont() : entry.font;
    if (current == entry.font && current->getRevision() == entry.fontRevision) {
        return;
    }

    entry.font = std::move(current);
    measure(entry);
}

void TextComponent2D::Pool::copy(std::size_t index, const nodes::Node&) {
    Entry copied = entries[index];
    entries.push_back(std::move(copied));
}

void TextComponent2D::Pool::run(nodes::Phase, const Batch&) {}

void TextComponent2D::Pool::setFont(std::size_t index, std::shared_ptr<text::Font> value) {
    Entry& entry = entries[index];
    entry.font = std::move(value);
    entry.followsDefault = false;
    entry.fontPath.clear();
    entry.settings.font.clear();
    measure(entry);
}

std::optional<math::Rect2D> TextComponent2D::Pool::getBounds(std::size_t index) const {
    return entries[index].bounds;
}

// The text turns and scales with its node, and the world color multiplies its colors and the alpha of its outline and shadow.
void TextComponent2D::Pool::draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) {
    Entry& entry = entries[index];
    refresh(entry);
    const nodes2d::Placement2D placement = nodes2d::Placement2D::of(world.transform);
    text::Style style = entry.style;
    style.rotation = placement.rotation;
    style.scale = placement.scale;
    style.color = style.color * world.color;
    style.outlineColor = style.outlineColor.withAlpha(style.outlineColor.a * world.color.a);
    style.shadowColor = style.shadowColor.withAlpha(style.shadowColor.a * world.color.a);
    renderer.drawText(*entry.font, entry.settings.text, placement.position, style, {.layer = entry.settings.layer + world.layer, .depth = world.depth, .sortOffset = world.sortOffset});
}

} // namespace haylen::graphics2d
