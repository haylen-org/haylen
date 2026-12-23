#include "3d/graphics/PointCloudComponent3D.hpp"

#include <optional>
#include <utility>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

PointCloudComponent3D::PointCloudComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<PointCloudKit3D> sharedKit) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)), kit(std::move(sharedKit)) {}

void PointCloudComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("PointCloudComponent3D");
    type.defaults();
    type.field<&Settings::pixelSpacing>("pixelSpacing", {.flags = animated});
    type.field<&Settings::size>("size", {.flags = animated});
    type.field<&Settings::shape>("shape", {.flags = saved});
    type.field<&Settings::color>("color", {.flags = animated});
    type.nested<&Settings::draw, &DrawOptions3D::screenSize>("screenSize", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::depthTest>("depthTest", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::lit>("lit", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::toneMapped>("toneMapped", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::fog>("fog", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::renderOrder>("renderOrder", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::layers>("layers", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::castsShadows>("castsShadows", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::receivesShadows>("receivesShadows", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::visible>("visible", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::pickable>("pickable", {.flags = saved});
}

void PointCloudComponent3D::setData(const nodes::Component& component, std::shared_ptr<const PointCloudData3D> data) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    Pool& pool = static_cast<Pool&>(place.pool);
    pool.getSource(place.index).data = std::move(data);
    pool.apply(place.index);
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> PointCloudComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

PointCloudComponent3D::Pool::Pool(const PointCloudComponent3D& cloudType, nodes3d::NodeTree3D& owner) : BillboardPool3D(cloudType, cloudType.meshes, owner), kit(cloudType.kit) {}

void PointCloudComponent3D::Pool::refresh(Entry& entry) {
    const Settings& settings = entry.settings;
    if (!entry.source.data) {
        release(entry);
        entry.drawn.reset();
        return;
    }

    PointCloud3D::Options options{
        .data = entry.source.data,
        .pixelSpacing = settings.pixelSpacing,
        .size = settings.size == 0.0F ? std::nullopt : std::optional(settings.size),
        .shape = settings.shape,
        .color = settings.color,
        .draw = settings.draw,
        .transform = entry.placed,
    };

    if (entry.drawn) {
        entry.drawn->setOptions(std::move(options));
        return;
    }

    entry.drawn = std::make_shared<PointCloud3D>(kit, std::move(options));
}

} // namespace haylen::graphics3d
