#include "3d/graphics/BillboardInstance3D.hpp"

#include <utility>

namespace haylen::graphics3d {

// A thing that keeps its size on the screen covers more of the world the farther it lies, so no sphere of the world holds it and it draws in every view of its layers.
void BillboardInstance3D::show(RenderWorld3D& world, const Billboard3D& billboard, RenderWorld3D::InstanceOptions options) {
    options.layers = billboard.layers;
    options.castsShadows = billboard.castsShadows;
    options.visible = billboard.visible;
    options.culled = !billboard.screenSize;
    if (!instance) {
        instance = world.add(options);
        return;
    }

    // The mesh of a text moves its vertices in place, so its instance takes the bounds again even with the same mesh.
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

void BillboardInstance3D::remove(RenderWorld3D& world) noexcept {
    if (instance) {
        world.remove(*std::exchange(instance, std::nullopt));
    }
}

} // namespace haylen::graphics3d
