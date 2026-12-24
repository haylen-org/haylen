#include "3d/graphics/ModelShape3D.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/gltf/NodeNames3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

ModelShape3D::ModelShape3D(const ModelData3D& source, std::string_view node) : model(source), states(source.nodes.size()) {
    if (model.skeleton) {
        pose.emplace(model.skeleton);
    }

    rest();
    if (node.empty()) {
        for (const std::size_t root : model.scenes.at(model.scene).roots) {
            collectParts(root);
        }
    } else {
        const std::size_t place = gltf::NodeNames3D::find(model.nodes, node, model.file);
        origin = states[place].matrix.getTranslation();
        collectParts(place);
    }

    if (parts.empty()) {
        throw std::invalid_argument(node.empty() ? std::format("The model \"{}\" shows no mesh to bake.", model.file) : std::format("The node \"{}\" of the model \"{}\" holds no mesh to bake.", node, model.file));
    }

    placeSlots();
}

std::size_t ModelShape3D::getVertexCount() const noexcept {
    std::size_t vertices = 0;
    for (const Part& part : parts) {
        vertices += model.meshes[part.mesh].data.getVertexCount();
    }

    return vertices;
}

void ModelShape3D::collectParts(std::size_t node) {
    const ModelData3D::Node& source = model.nodes[node];
    // A mesh of splats alone has no triangles to move.
    if (source.mesh && model.meshes[*source.mesh].data.getVertexCount() > 0) {
        if (source.copies.empty()) {
            parts.push_back({.node = node, .mesh = *source.mesh});
        }
        for (const math::Mat4& copy : source.copies) {
            parts.push_back({.node = node, .mesh = *source.mesh, .copy = copy});
        }
    }

    for (const std::size_t child : source.children) {
        collectParts(child);
    }
}

void ModelShape3D::placeSlots() {
    for (const Part& part : parts) {
        const auto [slots, added] = slotsOfMeshes.try_emplace(part.mesh);
        if (!added) {
            continue;
        }

        // A slot that no submesh draws takes the first one, which gains no triangle from it.
        const ModelData3D::Mesh& mesh = model.meshes[part.mesh];
        for (const MeshData3D::Submesh& submesh : mesh.data.getSubmeshes()) {
            const std::optional<std::size_t> material = submesh.material < mesh.materials.size() ? mesh.materials[submesh.material] : std::nullopt;
            const auto found = std::ranges::find(materials, material);
            const auto slot = static_cast<std::uint32_t>(found - materials.begin());
            if (found == materials.end()) {
                materials.push_back(material);
            }

            slots->second.resize(std::max<std::size_t>(slots->second.size(), submesh.material + 1));
            slots->second[submesh.material] = slot;
        }
    }
}

void ModelShape3D::rest() {
    for (std::size_t index = 0; index < states.size(); ++index) {
        const ModelData3D::Node& node = model.nodes[index];
        NodeState& state = states[index];
        state.transform = node.transform;
        state.visible = node.visible;
        state.weights = node.weights;
        if (state.weights.empty() && node.mesh) {
            state.weights = model.meshes[*node.mesh].weights;
        }
    }

    placeAll();
    if (pose) {
        pose->setRest();
        pose->computeModelMatrices();
    }
}

// The nodes of every scene take their place, since the node that bakes may stand outside the scene that the file shows.
void ModelShape3D::placeAll() {
    for (std::size_t node = 0; node < model.nodes.size(); ++node) {
        if (!model.nodes[node].parent) {
            place(node, math::Mat4::identity(), true);
        }
    }
}

void ModelShape3D::place(std::size_t node, const math::Mat4& parent, bool shown) {
    NodeState& state = states[node];
    state.matrix = parent * state.transform.toMatrix();
    state.shown = shown && state.visible;
    for (const std::size_t child : model.nodes[node].children) {
        place(child, state.matrix, state.shown);
    }
}

// A mesh of a skin stands where its joints carry it, whatever its node does.
MeshData3D ModelShape3D::join(bool tangents) const {
    std::vector<MeshData3D> meshes;
    std::vector<MeshTools3D::PlacedMesh> placed;
    meshes.reserve(parts.size());
    placed.reserve(parts.size());
    const math::Mat4 toOrigin = math::Mat4::compose(-origin, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    for (const Part& part : parts) {
        const NodeState& state = states[part.node];
        const bool skinned = model.nodes[part.node].skin.has_value();
        const math::Mat4 matrix = skinned ? math::Mat4::identity() : state.matrix;
        const MeshData3D& mesh = meshes.emplace_back(posePart(part, tangents));
        placed.push_back({.mesh = &mesh, .transform = toOrigin * (part.copy ? matrix * *part.copy : matrix), .slots = slotsOfMeshes.at(part.mesh)});
    }

    MeshData3D result = MeshTools3D::merge(placed);
    std::size_t first = 0;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const std::size_t count = meshes[index].getVertexCount();
        if (!states[parts[index].node].shown) {
            const auto begin = result.positions.begin() + static_cast<std::ptrdiff_t>(first);
            std::fill_n(begin, count, states[parts[index].node].matrix.getTranslation() - origin);
        }

        first += count;
    }

    return result;
}

MeshData3D ModelShape3D::posePart(const Part& part, bool tangents) const {
    const ModelData3D::Mesh& mesh = model.meshes[part.mesh];
    const MeshData3D& source = mesh.data;
    const std::optional<std::size_t> skin = model.nodes[part.node].skin;
    std::vector<math::Mat4> palette;
    if (skin) {
        const animation3d::Skin3D& bound = *model.skins[*skin];
        const std::size_t joints = bound.getJointCount();

        // The weights beside a mesh count the joints of the largest skin that bends it.
        palette.resize(mesh.skinWeights ? std::max(joints, mesh.skinWeights->getJointCount()) : joints);
        bound.computePalette(*pose, std::span(palette).first(joints));
    }

    // A node that gives fewer weights than its mesh has targets leaves the others at zero.
    std::vector<float> weights = states[part.node].weights;
    weights.resize(source.morphTargets.size());
    MeshData3D posed = skin && mesh.skinWeights ? MeshTools3D::pose(source, weights, *mesh.skinWeights, palette) : MeshTools3D::pose(source, weights, palette);
    posed.lods.clear();
    if (!tangents) {
        posed.tangents.clear();
    }

    return posed;
}

} // namespace haylen::graphics3d
