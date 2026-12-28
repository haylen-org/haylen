#include "world/Figure.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace marble {

using haylen::graphics3d::Material3D;
using haylen::graphics3d::ModelData3D;
using haylen::math::Mat4;

Figure::Figure(std::shared_ptr<haylen::graphics3d::RenderWorld3D> owner, const haylen::graphics3d::Model3D& model, const Mat4& where) : view(std::move(owner)), transform(where) {
    for (const ModelData3D::Node& node : model.getNodes()) {
        if (!node.mesh) {
            continue;
        }

        const std::span<const Material3D> materials = model.getMeshMaterials(*node.mesh);
        const Mat4 place = Mat4::compose(node.transform.position, node.transform.rotation, node.transform.scale);
        const auto instance = view->add({.mesh = model.getMeshes()[*node.mesh], .materials = {materials.begin(), materials.end()}, .transform = transform * place});
        parts.push_back({.name = node.name, .instance = instance, .place = place, .change = Mat4::identity()});
    }
}

Figure::~Figure() {
    for (const Part& part : parts) {
        view->remove(part.instance);
    }
}

void Figure::setTransform(const Mat4& value) {
    transform = value;
    for (const Part& part : parts) {
        show(part);
    }
}

void Figure::setPart(std::string_view name, const Mat4& change) {
    Part& part = find(name);
    part.change = change;
    show(part);
}

void Figure::setTint(std::string_view name, haylen::math::Color color) {
    view->setTint(find(name).instance, color);
}

Figure::Part& Figure::find(std::string_view name) {
    const auto found = std::ranges::find(parts, name, &Part::name);
    if (found == parts.end()) {
        throw std::invalid_argument(std::format("The model has no part \"{}\".", name));
    }

    return *found;
}

void Figure::show(const Part& part) {
    view->setTransform(part.instance, transform * part.place * part.change);
}

} // namespace marble
