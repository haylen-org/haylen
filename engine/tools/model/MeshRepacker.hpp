#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec4.hpp"
#include "model/GltfRepacker.hpp"

namespace haylen::tools::model {

// Writes meshes of Haylen into the file of a `GltfRepacker` as the attributes, the morph targets, the indices and the manifold of the meshes of glTF, for the parts of the model tool that change the meshes of a file.
class MeshRepacker final {
  public:
    // The vertex attributes of glTF that a mesh of Haylen keeps, which a written mesh holds again.
    static constexpr std::array<std::string_view, 8> kAttributes{"POSITION", "NORMAL", "TANGENT", "TEXCOORD_0", "TEXCOORD_1", "COLOR_0", "JOINTS_0", "WEIGHTS_0"};

    MeshRepacker() = delete;

    // Returns why a mesh of a document would lose a part of it as a mesh of Haylen, as the end of a sentence, or nothing for a mesh that keeps all of it.
    [[nodiscard]] static std::string findReason(const gltf::Document& document, std::size_t mesh);

    // Returns why a bake cannot change the mesh of a node, as the end of a sentence about the node, or nothing for a node whose mesh it can: a skin that bends the mesh, levels of detail, morph targets and what `findReason` finds.
    [[nodiscard]] static std::string findNodeReason(const gltf::Document& document, std::size_t node);

    // The joints of the skin that bends a mesh, or 0 for a mesh that no skin bends.
    [[nodiscard]] static std::size_t findJointCount(const gltf::Document& document, std::size_t mesh);

    // Writes the vertices of a mesh once and returns the attributes that its primitives name. Quantization keeps the normals, the tangents, the texture coordinates, the colors and the weights in fewer bits.
    [[nodiscard]] static core::Json writeAttributes(GltfRepacker& repacker, const graphics3d::MeshData3D& data, bool quantize);
    [[nodiscard]] static core::Json writeTargets(GltfRepacker& repacker, const graphics3d::MeshData3D& data);

    // Returns a primitive for each submesh with triangles, since the format takes no empty accessor, which keeps the material and the extras of the primitive of `original` at the place of its material slot.
    [[nodiscard]] static core::Json writePrimitives(GltfRepacker& repacker, const core::Json& original, const graphics3d::MeshData3D& data, std::span<const graphics3d::MeshData3D::Submesh> submeshes, const core::Json& attributes, const core::Json& targets, GltfRepacker::Use use);

    // Gives the manifold of a mesh the solid of its written vertices, whose positions lie in the accessor `positions`.
    static void writeManifold(GltfRepacker& repacker, core::Json& mesh, const graphics3d::MeshData3D& data, std::size_t positions);

  private:
    [[nodiscard]] static bool joinsByPosition(const gltf::Document& document, const gltf::Mesh& mesh);
    [[nodiscard]] static core::Json writePrimitive(const core::Json& original, const core::Json& attributes, std::size_t indices, const core::Json& targets);
    [[nodiscard]] static GltfRepacker::Data writeIntegers(std::span<const std::uint32_t> values, std::uint32_t highest, GltfRepacker::Use use);
    [[nodiscard]] static GltfRepacker::Data writeFloats(std::span<const float> values, gltf::Accessor::Type type, std::size_t count, bool bounds);
    [[nodiscard]] static GltfRepacker::Data writeNormalized(std::span<const float> values, gltf::Accessor::Type type, std::size_t count, gltf::Accessor::ComponentType componentType);
    [[nodiscard]] static GltfRepacker::Data writeWeights(std::span<const math::Vec4> weights);
    [[nodiscard]] static GltfRepacker::Data writeJoints(std::span<const std::array<std::uint16_t, 4>> joints);
    template <typename T> [[nodiscard]] static std::vector<std::uint8_t> asBytes(std::span<const T> values) {
        const std::span<const std::byte> bytes = std::as_bytes(values);
        const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
        return {first, first + bytes.size()};
    }
    // The floats of a list of vectors or colors, which hold floats alone.
    template <typename T> [[nodiscard]] static std::span<const float> asFloats(const std::vector<T>& values) noexcept {
        return {reinterpret_cast<const float*>(values.data()), values.size() * sizeof(T) / sizeof(float)};
    }
};

} // namespace haylen::tools::model
