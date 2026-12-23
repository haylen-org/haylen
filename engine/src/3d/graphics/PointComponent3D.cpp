#include "3d/graphics/PointComponent3D.hpp"

#include <utility>

#include "3d/graphics/StrokeKit3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/graphics/ComponentTextures.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

PointComponent3D::PointComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<StrokeKit3D> sharedKit, assets::Manager& manager) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)), kit(std::move(sharedKit)), assets(manager) {}

void PointComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("PointComponent3D");
    type.defaults();
    type.field<&Settings::points>("points", {.flags = saved});
    type.field<&Settings::colors>("colors", {.flags = saved});
    type.field<&Settings::sizes>("sizes", {.flags = saved});
    type.field<&Settings::rotations>("rotations", {.flags = saved, .unit = "radians"});
    type.field<&Settings::size>("size", {.flags = animated});
    type.field<&Settings::shape>("shape", {.flags = saved});
    type.field<&Settings::texture>("texture", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::filter>("filter", {.flags = saved});
    type.field<&Settings::wrap>("wrap", {.flags = saved});
    type.field<&Settings::rotation>("rotation", {.flags = animated, .unit = "radians"});
    type.field<&Settings::color>("color", {.flags = animated});
    type.nested<&Settings::draw, &DrawOptions3D::screenSize>("screenSize", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::depthTest>("depthTest", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::lit>("lit", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::toneMapped>("toneMapped", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::renderOrder>("renderOrder", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::layers>("layers", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::castsShadows>("castsShadows", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::visible>("visible", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::pickable>("pickable", {.flags = saved});
}

// The points that a component held before give way to those of the data.
void PointComponent3D::setData(const nodes::Component& component, std::shared_ptr<const PointData3D> data) {
    if (data) {
        data->validate();
    }

    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    Pool& pool = static_cast<Pool&>(place.pool);
    Settings& settings = pool.getSettings(place.index);
    settings.points.clear();
    settings.colors.clear();
    settings.sizes.clear();
    settings.rotations.clear();
    pool.getSource(place.index).data = std::move(data);
    pool.apply(place.index);
}

void PointComponent3D::setTexture(const nodes::Component& component, const graphics::Texture& texture) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    Pool& pool = static_cast<Pool&>(place.pool);
    Settings& settings = pool.getSettings(place.index);
    pool.getSource(place.index).texture = texture;
    graphics::ComponentTextures::describe(texture, settings.texture, settings.filter, settings.wrap);
    pool.apply(place.index);
}

std::vector<nodes::ComponentType::Asset> PointComponent3D::getAssets(const core::Json& options) const {
    Settings settings;
    readOptions(&settings, options);
    return {{.path = settings.texture, .type = "texture", .options = graphics::ComponentTextures::writeOptions(settings.filter, settings.wrap)}};
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> PointComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

PointComponent3D::Pool::Pool(const PointComponent3D& pointType, nodes3d::NodeTree3D& owner) : BillboardPool3D(pointType, pointType.meshes, owner), kit(pointType.kit), assets(pointType.assets) {}

// The points of the values take the place of data from code, and stay as they are while other values change.
void PointComponent3D::Pool::refresh(Entry& entry) {
    const Settings& settings = entry.settings;
    std::shared_ptr<const PointData3D>& data = entry.source.data;
    const bool same = data && settings.points == data->points && settings.colors == data->colors && settings.sizes == data->sizes && settings.rotations == data->rotations;
    if (!settings.points.empty() && !same) {
        data = std::make_shared<const PointData3D>(PointData3D{.points = settings.points, .colors = settings.colors, .sizes = settings.sizes, .rotations = settings.rotations});
    }

    graphics::ComponentTextures::resolve(assets, entry.source.texture, settings.texture, settings.filter, settings.wrap);
    if (!data) {
        release(entry);
        entry.drawn.reset();
        return;
    }

    Points3D::Options options{
        .data = data,
        .size = settings.size,
        .shape = settings.shape,
        .texture = entry.source.texture,
        .rotation = settings.rotation,
        .color = settings.color,
        .draw = settings.draw,
        .transform = entry.placed,
    };

    if (entry.drawn) {
        entry.drawn->setOptions(std::move(options));
        return;
    }

    entry.drawn = std::make_shared<Points3D>(kit, std::move(options));
}

} // namespace haylen::graphics3d
