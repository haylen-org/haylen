#include "3d/graphics/SpriteComponent3D.hpp"

#include <utility>

#include "3d/graphics/BillboardKit3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/graphics/ComponentTextures.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

SpriteComponent3D::SpriteComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<BillboardKit3D> sharedKit, assets::Manager& manager, const graphics::Device& textureDevice) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)), kit(std::move(sharedKit)), assets(manager), device(textureDevice) {}

void SpriteComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("SpriteComponent3D");
    type.defaults();
    type.field<&Settings::texture>("texture", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::filter>("filter", {.flags = saved});
    type.field<&Settings::wrap>("wrap", {.flags = saved});
    type.field<&Settings::source>("source", {.flags = saved});
    type.field<&Settings::offset>("offset", {.flags = saved});
    type.field<&Settings::originalSize>("originalSize", {.flags = saved});
    type.field<&Settings::size>("size", {.flags = animated});
    type.field<&Settings::pivot>("pivot", {.flags = saved});
    type.field<&Settings::rotation>("rotation", {.flags = animated, .unit = "radians"});
    type.field<&Settings::flipHorizontal>("flipHorizontal", {.flags = saved});
    type.field<&Settings::flipVertical>("flipVertical", {.flags = saved});
    type.field<&Settings::color>("color", {.flags = animated});
    type.field<&Settings::alphaMode>("alphaMode", {.flags = saved});
    type.field<&Settings::alphaCutoff>("alphaCutoff", {.flags = saved});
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
}

void SpriteComponent3D::setTexture(const nodes::Component& component, const graphics::Texture& texture) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    Pool& pool = static_cast<Pool&>(place.pool);
    Settings& settings = pool.getSettings(place.index);
    pool.getSource(place.index) = texture;
    graphics::ComponentTextures::describe(texture, settings.texture, settings.filter, settings.wrap);
    pool.apply(place.index);
}

std::vector<nodes::ComponentType::Asset> SpriteComponent3D::getAssets(const core::Json& options) const {
    Settings settings;
    readOptions(&settings, options);
    return {{.path = settings.texture, .type = "texture", .options = graphics::ComponentTextures::writeOptions(settings.filter, settings.wrap)}};
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> SpriteComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

SpriteComponent3D::Pool::Pool(const SpriteComponent3D& spriteType, nodes3d::NodeTree3D& owner) : BillboardPool3D(spriteType, spriteType.meshes, owner), kit(spriteType.kit), assets(spriteType.assets), device(spriteType.device) {}

void SpriteComponent3D::Pool::refresh(Entry& entry) {
    const Settings& settings = entry.settings;
    graphics::ComponentTextures::resolve(assets, entry.source, settings.texture, settings.filter.value_or(device.getDefaultFilter()), settings.wrap);
    if (!entry.source.isValid()) {
        release(entry);
        entry.drawn.reset();
        return;
    }

    Sprite3D::Options options{
        .texture = entry.source,
        .frame = {.source = {settings.source.x, settings.source.y, settings.source.z, settings.source.w}, .offset = settings.offset, .originalSize = settings.originalSize},
        .size = settings.size,
        .pivot = settings.pivot,
        .rotation = settings.rotation,
        .flipHorizontal = settings.flipHorizontal,
        .flipVertical = settings.flipVertical,
        .color = settings.color,
        .alphaMode = settings.alphaMode,
        .alphaCutoff = settings.alphaCutoff,
        .billboard = settings.billboard,
        .transform = entry.placed,
    };

    if (entry.drawn) {
        entry.drawn->setOptions(std::move(options));
        return;
    }

    entry.drawn = std::make_shared<Sprite3D>(kit, std::move(options));
}

} // namespace haylen::graphics3d
