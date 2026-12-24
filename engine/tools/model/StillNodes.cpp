#include "model/StillNodes.hpp"

#include <charconv>
#include <system_error>

#include "3d/gltf/NodeNames3D.hpp"

namespace haylen::tools::model {

StillNodes::StillNodes(const gltf::GltfDocument3D& document, const graphics3d::ModelData3D& model, std::span<const std::string> moving) : matrices(model.nodes.size()), still(model.nodes.size(), false), moves(model.nodes.size(), false), changing(document.lights.size(), false) {
    collectMoving(document);
    for (const std::string& name : moving) {
        moves[gltf::NodeNames3D::find(model.nodes, name, document.file)] = true;
    }

    for (const std::size_t root : model.scenes.at(model.scene).roots) {
        visit(model, root, math::Mat4::identity());
    }
}

void StillNodes::collectMoving(const gltf::GltfDocument3D& document) {
    for (const gltf::GltfAnimation3D& animation : document.animations) {
        for (const gltf::GltfAnimation3D::Channel& channel : animation.channels) {
            const std::optional<std::size_t> node = channel.node ? channel.node : findPlace(channel.pointer, "/nodes/");
            if (node && *node < moves.size()) {
                moves[*node] = true;
            }

            const std::optional<std::size_t> light = findPlace(channel.pointer, "/extensions/KHR_lights_punctual/lights/");
            if (light && *light < changing.size()) {
                changing[*light] = true;
            }
        }
    }
}

void StillNodes::visit(const graphics3d::ModelData3D& model, std::size_t node, const math::Mat4& parent) {
    const graphics3d::ModelData3D::Node& source = model.nodes[node];
    if (moves[node] || source.skin || source.bone || source.simulated || !source.visible) {
        return;
    }

    still[node] = true;
    matrices[node] = parent * source.transform.toMatrix();
    for (const std::size_t child : source.children) {
        visit(model, child, matrices[node]);
    }
}

std::optional<std::size_t> StillNodes::findPlace(std::string_view pointer, std::string_view prefix) noexcept {
    if (!pointer.starts_with(prefix)) {
        return std::nullopt;
    }

    pointer.remove_prefix(prefix.size());
    std::size_t place = 0;
    const std::from_chars_result read = std::from_chars(pointer.data(), pointer.data() + pointer.size(), place);
    return read.ec == std::errc{} ? std::optional(place) : std::nullopt;
}

} // namespace haylen::tools::model
