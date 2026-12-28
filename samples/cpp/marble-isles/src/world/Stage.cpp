#include "world/Stage.hpp"

#include <format>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace marble {

using haylen::graphics3d::Material3D;
using haylen::graphics3d::MeshInstance3D;
using haylen::graphics3d::Model3D;
using haylen::math::Mat4;
using haylen::physics3d::CollisionShape3D;
using haylen::physics3d::Physics3DPlugin;

Stage::Stage(haylen::core::Engine& owner) : engine(owner), world(owner.getService<haylen::nodes::NodesPlugin>().createWorld()) {
    view = engine.getService<haylen::graphics3d::Graphics3DPlugin>().getRenderWorld(*world);
    physics = engine.getService<Physics3DPlugin>().getWorld(*world);
}

Model3D Stage::loadModel(std::string_view name) const {
    return engine.getAssets().load<Model3D>("model3d", std::format("{}.glb", name));
}

haylen::graphics::Shader Stage::loadShader(std::string_view name) const {
    return engine.getAssets().load<haylen::graphics::Shader>("shader", std::format("shaders/{}.shader", name));
}

std::shared_ptr<const CollisionShape3D> Stage::makeShape(CollisionShape3D::Geometry geometry) const {
    return engine.getService<Physics3DPlugin>().createShape({.geometry = std::move(geometry)});
}

std::uint32_t Stage::getCategory(std::string_view name) const {
    return engine.getService<Physics3DPlugin>().getCategories().getBit(name);
}

MeshInstance3D Stage::addCopies(const Model3D& model, std::span<const Mat4> places, const std::optional<Material3D>& material) const {
    const std::span<const Material3D> own = model.getMeshMaterials(0);
    std::vector<Material3D> materials(own.begin(), own.end());
    if (material) {
        materials.assign(own.size(), *material);
    }

    const MeshInstance3D copies = view->add({.mesh = model.getMeshes()[0], .materials = std::move(materials)});
    view->setBatch(copies, places);
    return copies;
}

} // namespace marble
