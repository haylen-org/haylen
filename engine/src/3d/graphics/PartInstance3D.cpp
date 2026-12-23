#include "3d/graphics/PartInstance3D.hpp"

#include <utility>

namespace haylen::graphics3d {

void PartInstance3D::show(RenderWorld3D& world, RenderWorld3D::InstanceOptions options) {
    if (!instance) {
        instance = world.add(options);
        return;
    }

    // A part may move the vertices of its mesh in place, so its instance takes the bounds again even with the same mesh.
    world.setMesh(*instance, options.mesh);
    if (world.getMaterials(*instance) != options.materials) {
        world.setMaterials(*instance, std::move(options.materials));
    }

    world.setTransform(*instance, options.transform);
    world.setTint(*instance, options.tint);
    world.setCustomData(*instance, options.customData);
    world.setLayers(*instance, options.layers);
    world.setCastsShadows(*instance, options.castsShadows);
    world.setVisible(*instance, options.visible);
    world.setCulled(*instance, options.culled);
}

void PartInstance3D::remove(RenderWorld3D& world) noexcept {
    if (instance) {
        world.remove(*std::exchange(instance, std::nullopt));
    }
}

} // namespace haylen::graphics3d
