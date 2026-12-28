#include "3d/graphics/GltfVertices3D.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>

#include "3d/graphics/GltfMeshReader3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"

namespace haylen::graphics3d {

template <typename Visit> void GltfVertices3D::visitAccessors(const gltf::GltfMesh3D::Primitive& primitive, Visit visit) {
    for (const gltf::GltfMesh3D::Attribute& attribute : primitive.attributes) {
        visit(attribute.accessor);
    }

    for (const std::vector<gltf::GltfMesh3D::Attribute>& target : primitive.targets) {
        for (const gltf::GltfMesh3D::Attribute& attribute : target) {
            visit(attribute.accessor);
        }
    }
}

GltfVertices3D::GltfVertices3D(const gltf::GltfDocument3D& source, std::span<const std::size_t> meshes) : document(source) {
    for (const std::size_t mesh : meshes) {
        for (const gltf::GltfMesh3D::Primitive& primitive : document.meshes.at(mesh).primitives) {
            if (GltfMeshReader3D::isPart(primitive)) {
                visitAccessors(primitive, [this](std::size_t accessor) { ++uses[accessor]; });
            }
        }
    }
}

MeshData3D GltfVertices3D::read(std::size_t mesh, std::size_t primitive, std::array<std::uint32_t, 2> coordinateSets, std::size_t jointCount, Influences* influences) {
    const gltf::GltfMesh3D& owner = document.meshes[mesh];
    const gltf::GltfMesh3D::Primitive& source = owner.primitives[primitive];
    const std::optional<std::size_t> positions = source.findAttribute("POSITION");
    if (!positions) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::MissingProperty, std::format("The primitive {} of mesh {} of the glTF file \"{}\" has no positions, so it draws nothing. Export the model again from the tool that made it, so it follows glTF 2.0.", primitive, mesh, document.file));
    }

    const auto vertices = static_cast<std::size_t>(document.accessors.at(*positions).count);
    MeshData3D part;
    part.indices = readTriangles(document, source, vertices);
    const std::vector<std::uint32_t> chosen = hasOneCount(source, vertices) ? selectVertices(part.indices, vertices) : std::vector<std::uint32_t>();
    part.positions = readVec3(*positions, chosen);
    if (const std::optional<std::size_t> normals = source.findAttribute("NORMAL")) {
        part.normals = readVec3(*normals, chosen);
    }

    if (const std::optional<std::size_t> tangents = source.findAttribute("TANGENT")) {
        part.tangents = readVec4(*tangents, chosen);
    }

    if (const std::optional<std::size_t> uv0 = source.findAttribute(std::format("TEXCOORD_{}", coordinateSets[0]))) {
        part.uv0 = readVec2(*uv0, chosen);
    }

    if (const std::optional<std::size_t> uv1 = source.findAttribute(std::format("TEXCOORD_{}", coordinateSets[1]))) {
        part.uv1 = readVec2(*uv1, chosen);
    }

    if (const std::optional<std::size_t> colors = source.findAttribute("COLOR_0")) {
        part.colors = readColors(*colors, chosen);
    }

    readTargets(owner, source, chosen, part);
    if (jointCount > 0) {
        readSkin(mesh, primitive, jointCount, chosen, part);
    }

    release(source);

    // A flat primitive whose vertices hold more than four influences gives each corner a vertex of its own first, so its influences follow its corners.
    const bool flat = part.normals.empty();
    if (influences != nullptr) {
        addInfluences(getSkin(mesh, primitive, jointCount, kWideInfluences), chosen, flat ? std::span<const std::uint32_t>(part.indices) : std::span<const std::uint32_t>(), *influences);
        if (flat) {
            part = MeshTools3D::deindex(part);
        }
    }

    if (flat) {
        part.generateNormals(0.0F);
    }

    return part;
}

std::optional<std::vector<std::uint32_t>> GltfVertices3D::share(std::size_t mesh, std::size_t primitive, std::size_t otherMesh, std::size_t otherPrimitive) {
    const gltf::GltfMesh3D::Primitive& source = document.meshes[mesh].primitives[primitive];
    const gltf::GltfMesh3D::Primitive& other = document.meshes[otherMesh].primitives[otherPrimitive];
    const auto vertices = static_cast<std::size_t>(document.accessors.at(*source.findAttribute("POSITION")).count);
    std::vector<std::uint32_t> corners = readTriangles(document, source, vertices);
    std::vector<std::uint32_t> held = readTriangles(document, other, vertices);
    const std::vector<std::uint32_t> chosen = hasOneCount(other, vertices) ? selectVertices(held, vertices) : std::vector<std::uint32_t>();
    if (!chosen.empty()) {
        places.resize(std::max(places.size(), vertices), kUnplaced);
        for (std::uint32_t place = 0; place < chosen.size(); ++place) {
            places[chosen[place]] = place;
        }

        const bool holds = std::ranges::all_of(corners, [this, vertices](std::uint32_t corner) { return corner < vertices && places[corner] != kUnplaced; });
        if (holds) {
            std::ranges::transform(corners, corners.begin(), [this](std::uint32_t corner) { return places[corner]; });
        }

        std::ranges::for_each(chosen, [this](std::uint32_t vertex) { places[vertex] = kUnplaced; });
        if (!holds) {
            return std::nullopt;
        }
    }

    release(source);
    return corners;
}

// Lets go of the numbers of the accessors that no later primitive reads.
void GltfVertices3D::release(const gltf::GltfMesh3D::Primitive& primitive) {
    // clang-format off
    visitAccessors(primitive, [this](std::size_t accessor) {
        if (--uses[accessor] == 0) {
            values.erase(accessor);
        }
    });
    // clang-format on
}

// Strips and fans become lists of triangles that keep the winding of their first triangle, as glTF orders their corners.
std::vector<std::uint32_t> GltfVertices3D::readTriangles(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, std::size_t vertices) {
    std::vector<std::uint32_t> corners = GltfMeshReader3D::readCorners(document, primitive, vertices);
    if (primitive.mode == gltf::GltfMesh3D::Primitive::Mode::Triangles) {
        corners.resize(corners.size() / 3 * 3);
        return corners;
    }

    std::vector<std::uint32_t> triangles;
    const std::size_t count = corners.size() < 3 ? 0 : corners.size() - 2;
    triangles.reserve(count * 3);
    for (std::size_t triangle = 0; triangle < count; ++triangle) {
        if (primitive.mode == gltf::GltfMesh3D::Primitive::Mode::TriangleFan) {
            triangles.insert(triangles.end(), {corners[triangle + 1], corners[triangle + 2], corners[0]});
        } else if (triangle % 2 == 0) {
            triangles.insert(triangles.end(), {corners[triangle], corners[triangle + 1], corners[triangle + 2]});
        } else {
            triangles.insert(triangles.end(), {corners[triangle + 1], corners[triangle], corners[triangle + 2]});
        }
    }

    return triangles;
}

bool GltfVertices3D::hasOneCount(const gltf::GltfMesh3D::Primitive& primitive, std::size_t vertices) const {
    bool one = true;
    visitAccessors(primitive, [this, vertices, &one](std::size_t accessor) { one = one && document.accessors.at(accessor).count == vertices; });
    return one;
}

std::vector<std::uint32_t> GltfVertices3D::selectVertices(std::vector<std::uint32_t>& corners, std::size_t vertices) {
    std::vector<std::uint32_t> chosen;
    if (corners.empty() || std::ranges::max(corners) >= vertices) {
        return chosen;
    }

    places.resize(std::max(places.size(), vertices), kUnplaced);
    for (const std::uint32_t corner : corners) {
        if (places[corner] == kUnplaced) {
            places[corner] = static_cast<std::uint32_t>(chosen.size());
            chosen.push_back(corner);
        }
    }

    const bool every = chosen.size() == vertices;
    if (!every) {
        std::ranges::transform(corners, corners.begin(), [this](std::uint32_t corner) { return places[corner]; });
    }

    for (const std::uint32_t vertex : chosen) {
        places[vertex] = kUnplaced;
    }

    return every ? std::vector<std::uint32_t>() : chosen;
}

template <typename Value, typename Make> std::vector<Value> GltfVertices3D::readValues(std::size_t accessor, std::span<const std::uint32_t> chosen, Make make) {
    const auto held = values.find(accessor);
    std::vector<float> numbers = held == values.end() ? gltf::AccessorReader3D::readFloats(document, accessor) : std::move(held->second);
    const std::size_t components = document.accessors[accessor].getComponentCount();
    std::vector<Value> result(chosen.empty() ? numbers.size() / components : chosen.size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        const std::size_t vertex = chosen.empty() ? index : chosen[index];
        result[index] = make(std::span<const float>(numbers).subspan(vertex * components, components));
    }

    // The primitive that reads counts among the uses, and lets go of them once it is whole.
    if (uses[accessor] > 1) {
        values.insert_or_assign(accessor, std::move(numbers));
    } else if (held != values.end()) {
        values.erase(held);
    }

    return result;
}

std::vector<math::Vec2> GltfVertices3D::readVec2(std::size_t accessor, std::span<const std::uint32_t> chosen) {
    return readValues<math::Vec2>(accessor, chosen, [](std::span<const float> value) { return math::Vec2{value[0], value[1]}; });
}

std::vector<math::Vec3> GltfVertices3D::readVec3(std::size_t accessor, std::span<const std::uint32_t> chosen) {
    return readValues<math::Vec3>(accessor, chosen, [](std::span<const float> value) { return math::Vec3{value[0], value[1], value[2]}; });
}

std::vector<math::Vec4> GltfVertices3D::readVec4(std::size_t accessor, std::span<const std::uint32_t> chosen) {
    return readValues<math::Vec4>(accessor, chosen, [](std::span<const float> value) { return math::Vec4{value[0], value[1], value[2], value[3]}; });
}

// The colors of the vertices are linear, with three numbers or four, and three leave them opaque.
std::vector<math::Color> GltfVertices3D::readColors(std::size_t accessor, std::span<const std::uint32_t> chosen) {
    return readValues<math::Color>(accessor, chosen, [](std::span<const float> value) { return math::Color{value[0], value[1], value[2], value.size() == 4 ? value[3] : 1.0F}; });
}

const animation3d::SkinWeights3D& GltfVertices3D::getSkin(std::size_t mesh, std::size_t primitive, std::size_t jointCount, std::size_t influences) {
    std::vector<std::size_t> key{jointCount};
    for (const gltf::GltfMesh3D::Attribute& attribute : document.meshes[mesh].primitives[primitive].attributes) {
        if (attribute.name.starts_with("JOINTS_") || attribute.name.starts_with("WEIGHTS_")) {
            key.push_back(attribute.accessor);
        }
    }

    std::optional<HeldSkin>& held = skins[influences == kWideInfluences ? 1 : 0];
    if (!held || held->key != key) {
        held.reset();
        held.emplace(std::move(key), animation3d::SkinWeights3D::fromGltf(document, mesh, primitive, jointCount, influences));
    }

    return held->skin;
}

// A skin bends the vertices by their four largest weights, which add up to one again.
void GltfVertices3D::readSkin(std::size_t mesh, std::size_t primitive, std::size_t jointCount, std::span<const std::uint32_t> chosen, MeshData3D& part) {
    if (!document.meshes[mesh].primitives[primitive].findAttribute("JOINTS_0")) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::SkinMesh, std::format("The primitive {} of mesh {} of the glTF file \"{}\" has no joints, while a skin bends its mesh. Export the model again from the tool that made it, so it follows glTF 2.0.", primitive, mesh, document.file));
    }

    const animation3d::SkinWeights3D& skin = getSkin(mesh, primitive, jointCount, kNarrowInfluences);
    const std::span<const std::uint16_t> joints = skin.getJoints();
    const std::span<const float> weights = skin.getWeights();
    const std::size_t count = chosen.empty() ? skin.getVertexCount() : chosen.size();
    part.joints.resize(count);
    part.weights.resize(count);
    for (std::size_t index = 0; index < count; ++index) {
        const std::size_t first = (chosen.empty() ? index : chosen[index]) * kNarrowInfluences;
        part.joints[index] = {joints[first], joints[first + 1], joints[first + 2], joints[first + 3]};
        part.weights[index] = {weights[first], weights[first + 1], weights[first + 2], weights[first + 3]};
    }
}

void GltfVertices3D::readTargets(const gltf::GltfMesh3D& mesh, const gltf::GltfMesh3D::Primitive& primitive, std::span<const std::uint32_t> chosen, MeshData3D& part) {
    const std::vector<std::string> names = readTargetNames(mesh);
    for (std::size_t index = 0; index < primitive.targets.size(); ++index) {
        MeshData3D::MorphTarget target;
        target.name = index < names.size() ? names[index] : std::string{};
        for (const gltf::GltfMesh3D::Attribute& attribute : primitive.targets[index]) {
            if (attribute.name == "POSITION") {
                target.positions = readVec3(attribute.accessor, chosen);
            } else if (attribute.name == "NORMAL") {
                target.normals = readVec3(attribute.accessor, chosen);
            } else if (attribute.name == "TANGENT") {
                target.tangents = readVec3(attribute.accessor, chosen);
            }
        }

        part.morphTargets.push_back(std::move(target));
    }
}

// The names of the morph targets that the `extras` of a mesh give, as the tools that write glTF agree on, or none unless it names every target.
std::vector<std::string> GltfVertices3D::readTargetNames(const gltf::GltfMesh3D& mesh) {
    std::vector<std::string> names;
    const auto found = mesh.extras.is_object() ? mesh.extras.find("targetNames") : mesh.extras.end();
    if (found == mesh.extras.end() || !found->is_array() || found->size() != mesh.getTargetCount()) {
        return names;
    }

    for (const core::Json& name : *found) {
        if (!name.is_string()) {
            return {};
        }

        names.push_back(name.get<std::string>());
    }

    return names;
}

void GltfVertices3D::addInfluences(const animation3d::SkinWeights3D& skin, std::span<const std::uint32_t> chosen, std::span<const std::uint32_t> corners, Influences& into) {
    const std::span<const std::uint16_t> joints = skin.getJoints();
    const std::span<const float> weights = skin.getWeights();
    const std::size_t count = chosen.empty() ? skin.getVertexCount() : chosen.size();
    for (std::size_t index = 0, added = corners.empty() ? count : corners.size(); index < added; ++index) {
        const std::size_t place = corners.empty() ? index : corners[index];
        const std::size_t first = (chosen.empty() ? place : chosen[place]) * kWideInfluences;
        const std::span<const std::uint16_t> named = joints.subspan(first, kWideInfluences);
        const std::span<const float> weighed = weights.subspan(first, kWideInfluences);
        into.joints.insert(into.joints.end(), named.begin(), named.end());
        into.weights.insert(into.weights.end(), weighed.begin(), weighed.end());
    }
}

} // namespace haylen::graphics3d
