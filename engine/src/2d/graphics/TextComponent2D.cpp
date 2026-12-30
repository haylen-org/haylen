#include "2d/graphics/TextComponent2D.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/SystemFonts.hpp"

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

void TextComponent2D::setFont(const nodes::Component& component, std::shared_ptr<text::FontFamily> value) {
    if (!value) {
        throw std::invalid_argument("A text component needs a font family.");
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

// A family made in code stays while the path of the font stays empty.
void TextComponent2D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const Settings& settings = entry.settings;
    if (!entry.family || settings.font != entry.fontPath) {
        entry.followsDefault = settings.font.empty();
        entry.family = entry.followsDefault ? engine.getService<text::FontLibrary>().getDefaultFamily() : load(settings.font);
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
    layOut(entry);
}

std::shared_ptr<text::FontFamily> TextComponent2D::Pool::load(const std::string& path) {
    std::shared_ptr<text::Font> font = engine.getAssets().load<std::shared_ptr<text::Font>>("font", path);
    std::weak_ptr<text::FontFamily>& kept = families[path];
    std::shared_ptr<text::FontFamily> family = kept.lock();
    if (!family || family->getFaces().regular != font) {
        family = std::make_shared<text::FontFamily>(text::FontFamily::Faces{.regular = std::move(font), .systemFonts = engine.getService<text::FontLibrary>().getSystemFonts()});
        kept = family;
    }

    return family;
}

std::uint64_t TextComponent2D::Pool::getSystemRevision(const text::FontFamily& family) {
    const std::shared_ptr<text::SystemFonts>& fonts = family.getFaces().systemFonts;
    return fonts ? fonts->getRevision() : 0;
}

// The entry keeps its layout, since a family keeps only the layouts used last, which a scene of many texts would lay out again in every frame.
void TextComponent2D::Pool::layOut(Entry& entry) {
    entry.familyRevision = entry.family->getRevision();
    entry.systemRevision = getSystemRevision(*entry.family);
    entry.layout = entry.family->layout(entry.settings.text, entry.style);
    const math::Vec2 block = entry.layout->size;
    const math::Vec2 anchor = entry.style.anchor;
    entry.bounds = {-anchor.x * block.x, -anchor.y * block.y, block.x, block.y};
}

void TextComponent2D::Pool::refresh(Entry& entry) {
    std::shared_ptr<text::FontFamily> current = entry.followsDefault ? engine.getService<text::FontLibrary>().getDefaultFamily() : entry.family;
    const bool arrived = entry.layout->waitingForFonts && getSystemRevision(*current) != entry.systemRevision;
    if (current == entry.family && !arrived && current->getRevision() == entry.familyRevision) {
        return;
    }

    entry.family = std::move(current);
    layOut(entry);
}

void TextComponent2D::Pool::copy(std::size_t index, const nodes::Node&) {
    Entry copied = entries[index];
    entries.push_back(std::move(copied));
}

void TextComponent2D::Pool::run(nodes::Phase, const Batch&) {}

void TextComponent2D::Pool::setFont(std::size_t index, std::shared_ptr<text::FontFamily> value) {
    Entry& entry = entries[index];
    entry.family = std::move(value);
    entry.followsDefault = false;
    entry.fontPath.clear();
    entry.settings.font.clear();
    layOut(entry);
}

// The outline and the blur of the shadow scale with the text, while the shadow keeps its offset on the canvas as its node turns and scales. So the offset counts on every side, divided by the scale of the node.
std::optional<DrawablePool2D::Bounds> TextComponent2D::Pool::getBounds(std::size_t index, const nodes2d::WorldState2D& world) const {
    const Entry& entry = entries[index];
    const text::Style& style = entry.style;
    if (style.shadowColor.a <= 0.0F) {
        return Bounds{.content = entry.bounds, .drawn = entry.bounds.expanded(style.outlineWidth)};
    }

    const math::Rect2D area = entry.bounds.expanded(style.outlineWidth + style.shadowBlur);
    const math::Vec2 scale = nodes2d::NodePlacement2D::of(world.transform).scale;
    if (scale.x == 0.0F || scale.y == 0.0F) {
        return Bounds{.content = entry.bounds, .drawn = area};
    }

    const float offset = style.shadowOffset.getLength();
    const math::Vec2 reach{offset / std::fabs(scale.x), offset / std::fabs(scale.y)};
    return Bounds{.content = entry.bounds, .drawn = {area.x - reach.x, area.y - reach.y, area.width + reach.x * 2.0F, area.height + reach.y * 2.0F}};
}

DrawablePool2D::Standing TextComponent2D::Pool::getStanding(std::size_t index, const nodes2d::WorldState2D& world) const {
    return {.layer = entries[index].settings.layer + world.layer, .depth = world.depth, .y = world.transform.getTranslation().y + world.sortOffset};
}

// The text turns and scales with its node, and the world color multiplies its colors and the alpha of its outline and shadow.
void TextComponent2D::Pool::draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) {
    Entry& entry = entries[index];
    refresh(entry);
    const nodes2d::NodePlacement2D placement = nodes2d::NodePlacement2D::of(world.transform);
    text::Style style = entry.style;
    style.rotation = placement.rotation;
    style.scale = placement.scale;
    style.color = style.color * world.color;
    style.outlineColor = style.outlineColor.withAlpha(style.outlineColor.a * world.color.a);
    style.shadowColor = style.shadowColor.withAlpha(style.shadowColor.a * world.color.a);
    renderer.drawText(*entry.layout, placement.position, style, {}, {.layer = entry.settings.layer + world.layer, .depth = world.depth, .sortOffset = world.sortOffset});
}

} // namespace haylen::graphics2d
