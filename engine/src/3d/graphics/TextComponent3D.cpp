#include "3d/graphics/TextComponent3D.hpp"

#include <stdexcept>
#include <utility>

#include "3d/graphics/BillboardKit3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace haylen::graphics3d {

TextComponent3D::TextComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<BillboardKit3D> sharedKit, assets::Manager& manager, text::FontLibrary& library) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)), kit(std::move(sharedKit)), assets(manager), fonts(library) {}

void TextComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("TextComponent3D");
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
    type.nested<&Settings::billboard, &Billboard3D::mode>("billboard", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::screenSize>("screenSize", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::pixelsPerMeter>("pixelsPerMeter", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::depthTest>("depthTest", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::lit>("lit", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::toneMapped>("toneMapped", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::fog>("fog", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::renderOrder>("renderOrder", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::layers>("layers", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::castsShadows>("castsShadows", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::receivesShadows>("receivesShadows", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::visible>("visible", {.flags = saved});
    type.nested<&Settings::billboard, &Billboard3D::pickable>("pickable", {.flags = saved});
    type.field<&Settings::followsTextScale>("followsTextScale", {.flags = saved});
    type.field<&Settings::followsContrast>("followsContrast", {.flags = saved});
}

void TextComponent3D::setFamily(const nodes::Component& component, std::shared_ptr<text::FontFamily> family) {
    if (!family) {
        throw std::invalid_argument("A text component needs a font.");
    }

    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    Pool& pool = static_cast<Pool&>(place.pool);
    pool.getSource(place.index) = {.family = std::move(family)};
    pool.getSettings(place.index).font.clear();
    pool.apply(place.index);
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> TextComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

TextComponent3D::Pool::Pool(const TextComponent3D& textType, nodes3d::NodeTree3D& owner) : BillboardPool3D(textType, textType.meshes, owner), kit(textType.kit), assets(textType.assets), fonts(textType.fonts) {}

// A family made in code stays while the path of the font stays empty.
void TextComponent3D::Pool::refresh(Entry& entry) {
    const Settings& settings = entry.settings;
    if (settings.font != entry.source.path) {
        entry.source.family = settings.font.empty() ? nullptr : std::make_shared<text::FontFamily>(text::FontFamily::Faces{.regular = assets.load<std::shared_ptr<text::Font>>("font", settings.font), .systemFonts = fonts.getSystemFonts()});
        entry.source.path = settings.font;
    }

    text::Style style;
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

    Text3D::Options options{.text = settings.text, .family = entry.source.family, .style = std::move(style), .anchor = settings.anchor, .billboard = settings.billboard, .transform = entry.placed, .followsTextScale = settings.followsTextScale, .followsContrast = settings.followsContrast};
    if (entry.drawn) {
        entry.drawn->setOptions(std::move(options));
        return;
    }

    entry.drawn = std::make_shared<Text3D>(kit, fonts.getDefaultFamily(), std::move(options));
}

} // namespace haylen::graphics3d
