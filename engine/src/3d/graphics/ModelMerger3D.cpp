#include "3d/graphics/ModelMerger3D.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <memory>
#include <set>
#include <string_view>
#include <tuple>
#include <utility>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

void ModelMerger3D::merge(ModelData3D& model) {
    ModelMerger3D merger(model);
    merger.findCandidates();
    merger.dropLoners();
    merger.takeParts();
    merger.dropMeshes();
    merger.sortParts();

    std::size_t first = 0;
    std::size_t vertices = 0;
    for (std::size_t index = 0; index < merger.parts.size(); ++index) {
        const std::size_t count = merger.parts[index].data.getVertexCount();
        const bool full = vertices + count > kMaxVertices;
        if (index > first && (full || merger.parts[index].key != merger.parts[first].key)) {
            merger.addMerged(std::span(merger.parts).subspan(first, index - first));
            first = index;
            vertices = 0;
        }

        vertices += count;
    }

    if (first < merger.parts.size()) {
        merger.addMerged(std::span(merger.parts).subspan(first));
    }
}

// A node of several scenes stays as it is, and so does a mesh that several nodes draw, whose copies already share one draw.
void ModelMerger3D::findCandidates() {
    std::set<std::string_view> targets;
    for (const std::shared_ptr<const animation3d::Clip3D>& clip : model.clips) {
        for (const animation3d::Track3D& track : clip->getTracks()) {
            targets.insert(track.getTarget());
        }
    }

    scenesOfNodes.assign(model.nodes.size(), 0);
    nodesOfMeshes.assign(model.meshes.size(), 0);
    animated.resize(model.nodes.size());
    for (std::size_t node = 0; node < model.nodes.size(); ++node) {
        animated[node] = targets.contains(model.nodes[node].name);
        if (model.nodes[node].mesh) {
            ++nodesOfMeshes[*model.nodes[node].mesh];
        }
    }

    for (const ModelData3D::Scene& scene : model.scenes) {
        for (const std::size_t root : scene.roots) {
            ++scenesOfNodes[root];
        }
    }

    for (std::size_t scene = 0; scene < model.scenes.size(); ++scene) {
        for (const std::size_t root : model.scenes[scene].roots) {
            if (scenesOfNodes[root] == 1) {
                visit(root, scene, math::Mat4::identity());
            }
        }
    }
}

// Whatever lies under a node that moves, hides, belongs to the skeleton or keeps a person from selecting it stays as it is.
void ModelMerger3D::visit(std::size_t node, std::size_t scene, const math::Mat4& parent) {
    const ModelData3D::Node& source = model.nodes[node];
    if (animated[node] || source.simulated || source.bone || !source.visible || !source.selectable || !source.hoverable) {
        return;
    }

    const math::Mat4 transform = parent * source.transform.toMatrix();
    if (isMergeable(source)) {
        candidates.push_back({.node = node, .scene = scene, .transform = transform});
    }

    for (const std::size_t child : source.children) {
        visit(child, scene, transform);
    }
}

// A joined mesh holds no skin, morph targets or levels of detail, so a mesh whose levels the build of the app made joins with its finest one and any other mesh with levels stays, and it draws in one place of the order of its view, so the surfaces that let light through stay apart, and an impostor keeps the space of its own mesh that its views lie in. A mesh whose materials change with the variants of the file stays too.
bool ModelMerger3D::isMergeable(const ModelData3D::Node& node) const {
    if (!node.mesh || node.skin || !node.copies.empty() || nodesOfMeshes[*node.mesh] != 1) {
        return false;
    }

    const ModelData3D::Mesh& mesh = model.meshes[*node.mesh];
    const MeshData3D& data = mesh.data;
    if (data.submeshes.empty() || mesh.splats || mesh.lines || mesh.points || mesh.cloud || mesh.skinWeights || !data.joints.empty() || !data.morphTargets.empty() || std::ranges::any_of(data.lods, [](const MeshData3D::Lod& lod) { return lod.error == 0.0F; }) || data.getVertexCount() > kMaxVertices) {
        return false;
    }

    // clang-format off
    const bool opaque = std::ranges::none_of(mesh.materials, [this](const std::optional<std::size_t>& material) {
        if (!material) {
            return false;
        }

        const ModelData3D::Material& held = model.materials[*material];
        const Material3D::Options& options = held.options;
        return held.impostor || options.alphaMode == Material3D::AlphaMode::Blend || options.transmission > 0.0F;
    });
    // clang-format on
    return opaque && joinsLightMap(node, mesh) && std::ranges::all_of(mesh.variantMaterials, [&mesh](const std::vector<std::optional<std::size_t>>& variant) { return variant == mesh.materials; });
}

// The place of a node in its light map joins the second texture coordinates of its mesh, which nothing else may read then. A node that the bake left out has no place that coordinates could give.
bool ModelMerger3D::joinsLightMap(const ModelData3D::Node& node, const ModelData3D::Mesh& mesh) const {
    if (node.lightMapPlaces.empty() || node.lightMapPlaces.front() == Copies3D::kWholeLightMap) {
        return true;
    }

    const math::Vec4& place = node.lightMapPlaces.front();
    if (mesh.data.uv1.empty() || place.z <= 0.0F || place.w <= 0.0F) {
        return false;
    }

    // clang-format off
    return std::ranges::all_of(mesh.materials, [this](const std::optional<std::size_t>& material) {
        if (!material) {
            return true;
        }

        const Material3D::Options& options = model.materials[*material].options;
        const auto readsFirst = [](const Material3D::TextureTransform* transform) { return transform->texCoord == 0; };
        const auto readsApart = [&options](const Material3D::Map* map) {
            const bool placed = map == &options.lightMap || (map->layer >= 0 && (map == &options.lightMapDirection || map == &options.shadowMask));
            return placed ? map->transform == Material3D::TextureTransform{.texCoord = 1} : map->transform.texCoord == 0;
        };
        return std::ranges::all_of(Material3D::getTransforms(options), readsFirst) && std::ranges::all_of(Material3D::getMaps(options), readsApart);
    });
    // clang-format on
}

ModelMerger3D::Key ModelMerger3D::makeKey(const Candidate& candidate, std::size_t submesh) const {
    const ModelData3D::Mesh& mesh = model.meshes[*model.nodes[candidate.node].mesh];
    const std::optional<std::size_t>& material = mesh.materials[mesh.data.submeshes[submesh].material];
    Key key{.scene = candidate.scene, .material = material ? static_cast<std::int64_t>(*material) : -1};
    for (const auto& [name, semantic] : core::EnumNames<MeshData3D::Semantic>::kNames) {
        key.attributes |= mesh.data.has(semantic) ? 1U << static_cast<std::uint32_t>(semantic) : 0U;
    }

    return key;
}

// A mesh that shares no material with another gains nothing from joining, so it stays with its node.
void ModelMerger3D::dropLoners() {
    std::map<Key, std::size_t> counts;
    for (const Candidate& candidate : candidates) {
        const std::size_t submeshes = model.meshes[*model.nodes[candidate.node].mesh].data.submeshes.size();
        for (std::size_t submesh = 0; submesh < submeshes; ++submesh) {
            ++counts[makeKey(candidate, submesh)];
        }
    }

    // clang-format off
    std::erase_if(candidates, [this, &counts](const Candidate& candidate) {
        const std::size_t submeshes = model.meshes[*model.nodes[candidate.node].mesh].data.submeshes.size();
        for (std::size_t submesh = 0; submesh < submeshes; ++submesh) {
            if (counts[makeKey(candidate, submesh)] > 1) {
                return false;
            }
        }

        return true;
    });
    // clang-format on
}

// The nodes keep everything but their meshes.
void ModelMerger3D::takeParts() {
    taken.assign(model.meshes.size(), false);
    for (const Candidate& candidate : candidates) {
        std::optional<std::size_t>& place = model.nodes[candidate.node].mesh;
        MeshData3D& mesh = model.meshes[*place].data;
        std::vector<math::Vec4>& baked = model.nodes[candidate.node].lightMapPlaces;
        if (!baked.empty()) {
            const math::Vec4 part = baked.front();
            std::ranges::for_each(mesh.uv1, [part](math::Vec2& coordinates) { coordinates = {coordinates.x * part.z + part.x, coordinates.y * part.w + part.y}; });
            baked.clear();
        }

        std::vector<MeshData3D> submeshes = MeshTools3D::splitSubmeshes(mesh);
        for (std::size_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            if (submeshes[submesh].getIndexCount() == 0) {
                continue;
            }

            submeshes[submesh].submeshes.front().material = 0;
            const math::Vec3 center = candidate.transform.apply(submeshes[submesh].sphere.center);
            parts.push_back({.key = makeKey(candidate, submesh), .data = std::move(submeshes[submesh]), .transform = candidate.transform, .center = center});
        }

        taken[*place] = true;
        place.reset();
    }
}

// The meshes whose triangles joined others leave the model, and the nodes follow the ones that stay to their new places.
void ModelMerger3D::dropMeshes() {
    std::vector<std::size_t> places(model.meshes.size());
    std::vector<ModelData3D::Mesh> kept;
    for (std::size_t mesh = 0; mesh < model.meshes.size(); ++mesh) {
        places[mesh] = kept.size();
        if (!taken[mesh]) {
            kept.push_back(std::move(model.meshes[mesh]));
        }
    }

    model.meshes = std::move(kept);
    for (ModelData3D::Node& node : model.nodes) {
        if (node.mesh) {
            node.mesh = places[*node.mesh];
        }
    }
}

// The parts of a key run along a curve that visits near places one after another, so each joined mesh covers one part of the scene.
void ModelMerger3D::sortParts() {
    if (parts.empty()) {
        return;
    }

    std::vector<math::Vec3> centers;
    centers.reserve(parts.size());
    for (const Part& part : parts) {
        centers.push_back(part.center);
    }

    const math::Box3D box = MeshData3D::computeBounds(centers).first;
    const math::Vec3 size = box.max - box.min;
    const float longest = std::max({size.x, size.y, size.z});
    const float cells = longest > 0.0F ? 1023.0F / longest : 0.0F;
    for (Part& part : parts) {
        const math::Vec3 cell = (part.center - box.min) * cells;
        part.order = spreadBits(static_cast<std::uint32_t>(cell.x)) | spreadBits(static_cast<std::uint32_t>(cell.y)) << 1U | spreadBits(static_cast<std::uint32_t>(cell.z)) << 2U;
    }

    std::ranges::stable_sort(parts, [](const Part& lhs, const Part& rhs) { return std::tie(lhs.key, lhs.order) < std::tie(rhs.key, rhs.order); });
}

// The joined mesh draws all its parts through one slot, so as one submesh, on a node of its own at the root of the scene.
void ModelMerger3D::addMerged(std::span<const Part> merged) {
    static constexpr std::array<std::uint32_t, 1> kOneSlot{0};
    std::vector<MeshTools3D::PlacedMesh> placed;
    placed.reserve(merged.size());
    for (const Part& part : merged) {
        placed.push_back({.mesh = &part.data, .transform = part.transform, .slots = kOneSlot});
    }

    ModelData3D::Mesh joined;
    joined.data = MeshTools3D::merge(placed);
    const Key& key = merged.front().key;
    joined.materials = {key.material < 0 ? std::optional<std::size_t>{} : static_cast<std::size_t>(key.material)};
    joined.variantMaterials.assign(model.variants.size(), joined.materials);

    std::string name = makeName();
    joined.name = name;
    model.scenes[key.scene].roots.push_back(model.nodes.size());
    model.nodes.push_back({.name = std::move(name), .mesh = model.meshes.size()});
    model.meshes.push_back(std::move(joined));
}

// A name that a node of the file holds already goes to no other node.
std::string ModelMerger3D::makeName() {
    std::string name = std::format("merged {}", names++);
    while (std::ranges::any_of(model.nodes, [&name](const ModelData3D::Node& node) { return node.name == name; })) {
        name = std::format("merged {}", names++);
    }

    return name;
}

// Spreads the 10 lowest bits of a cell to every third bit.
std::uint32_t ModelMerger3D::spreadBits(std::uint32_t value) noexcept {
    value = (value | value << 16U) & 0x030000FFU;
    value = (value | value << 8U) & 0x0300F00FU;
    value = (value | value << 4U) & 0x030C30C3U;
    return (value | value << 2U) & 0x09249249U;
}

} // namespace haylen::graphics3d
