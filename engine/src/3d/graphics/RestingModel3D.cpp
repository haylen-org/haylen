#include "3d/graphics/RestingModel3D.hpp"

#include <optional>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"

namespace haylen::graphics3d {

std::vector<RestingModel3D::Placement> RestingModel3D::getPlacements(const Model3D& model) {
    std::vector<Placement> placements;
    if (model.getScenes().empty()) {
        return placements;
    }

    for (const std::size_t root : model.getScenes()[model.getScene()].roots) {
        place(model, root, math::Mat4::identity(), placements);
    }

    return placements;
}

void RestingModel3D::place(const Model3D& model, std::size_t node, const math::Mat4& parent, std::vector<Placement>& placements) {
    const ModelData3D::Node& source = model.getNodes()[node];
    if (!source.visible) {
        return;
    }

    const math::Mat4 transform = parent * source.transform.toMatrix();
    if (source.mesh && (model.getMeshes()[*source.mesh].isValid() || model.getSplats(*source.mesh))) {
        placements.push_back({.node = node, .transform = source.skin ? math::Mat4::identity() : transform});
    }

    for (const std::size_t child : source.children) {
        place(model, child, transform, placements);
    }
}

math::Box3D RestingModel3D::getBounds(const Model3D& model) {
    std::optional<math::Box3D> bounds;
    for (const Placement& placement : getPlacements(model)) {
        const ModelData3D::Node& node = model.getNodes()[placement.node];
        const Mesh3D& mesh = model.getMeshes()[*node.mesh];
        const math::Box3D box = mesh.isValid() ? mesh.getBox() : model.getSplats(*node.mesh)->getBounds();
        if (node.copies.empty() || !mesh.isValid()) {
            const math::Box3D placed = box.transformed(placement.transform);
            bounds = bounds ? bounds->merged(placed) : placed;
            continue;
        }

        for (const math::Mat4& copy : node.copies) {
            const math::Box3D placed = box.transformed(placement.transform * copy);
            bounds = bounds ? bounds->merged(placed) : placed;
        }
    }

    return bounds.value_or(math::Box3D{});
}

} // namespace haylen::graphics3d
