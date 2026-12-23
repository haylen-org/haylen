#include "3d/graphics/ModelShape3D.hpp"

#include <algorithm>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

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
        const auto found = std::ranges::find(model.nodes, node, &ModelData3D::Node::name);
        if (found == model.nodes.end()) {
            throw std::invalid_argument(std::format("The model \"{}\" has no node named \"{}\".", model.file, node));
        }

        const auto place = static_cast<std::size_t>(found - model.nodes.begin());
        origin = states[place].matrix.getTranslation();
        collectParts(place);
    }

    if (parts.empty()) {
        throw std::invalid_argument(node.empty() ? std::format("The model \"{}\" shows no mesh to bake.", model.file) : std::format("The node \"{}\" of the model \"{}\" holds no mesh to bake.", node, model.file));
    }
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
    std::vector<math::Mat4> transforms;
    meshes.reserve(parts.size());
    transforms.reserve(parts.size());
    const math::Mat4 toOrigin = math::Mat4::compose(-origin, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    for (const Part& part : parts) {
        const NodeState& state = states[part.node];
        const bool skinned = model.nodes[part.node].skin.has_value();
        const math::Mat4 matrix = skinned ? math::Mat4::identity() : state.matrix;
        meshes.push_back(posePart(part, tangents));
        transforms.push_back(toOrigin * (part.copy ? matrix * *part.copy : matrix));
    }

    MeshData3D result = MeshTools3D::merge(meshes, transforms);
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

std::vector<std::optional<std::size_t>> ModelShape3D::joinSlots(MeshData3D& mesh) const {
    // The slots of the joined mesh are those of the meshes of the parts, one after another.
    std::vector<std::optional<std::size_t>> slots;
    for (const Part& part : parts) {
        const ModelData3D::Mesh& source = model.meshes[part.mesh];
        std::size_t count = 0;
        for (const MeshData3D::Submesh& submesh : source.data.getSubmeshes()) {
            count = std::max(count, static_cast<std::size_t>(submesh.material) + 1);
        }
        for (std::size_t slot = 0; slot < count; ++slot) {
            slots.push_back(slot < source.materials.size() ? source.materials[slot] : std::nullopt);
        }
    }

    std::vector<std::optional<std::size_t>> materials;
    std::vector<std::uint32_t> indices;
    std::vector<MeshData3D::Submesh> submeshes;
    indices.reserve(mesh.indices.size());
    for (const MeshData3D::Submesh& submesh : mesh.submeshes) {
        if (std::ranges::find(materials, slots.at(submesh.material)) == materials.end()) {
            materials.push_back(slots.at(submesh.material));
        }
    }
    for (std::size_t slot = 0; slot < materials.size(); ++slot) {
        const auto first = static_cast<std::uint32_t>(indices.size());
        for (const MeshData3D::Submesh& submesh : mesh.submeshes) {
            if (slots.at(submesh.material) == materials[slot]) {
                const auto begin = mesh.indices.begin() + static_cast<std::ptrdiff_t>(submesh.firstIndex);
                indices.insert(indices.end(), begin, begin + static_cast<std::ptrdiff_t>(submesh.indexCount));
            }
        }

        submeshes.push_back({.firstIndex = first, .indexCount = static_cast<std::uint32_t>(indices.size()) - first, .material = static_cast<std::uint32_t>(slot)});
    }

    mesh.indices = std::move(indices);
    mesh.submeshes = std::move(submeshes);
    return materials;
}

} // namespace haylen::graphics3d
