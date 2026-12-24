#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/MeshBooleans3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::tools::model {

// Joins, cuts or intersects the mesh of a node of a glTF file of an app with the mesh of another node where both stand in the file, so an app whose shapes never change while it runs carries no booleans. The first node keeps its place and takes the result, whose faces keep the materials and the attributes of the meshes that they come from, and the other node no longer shows a mesh. The mesh of the first node changes in place when no other node shows it. The mesh of the other node stays in the file, since a collider may name it. The file comes out with plain data, which the preparation of the app compresses again. Throws `std::invalid_argument` with a sentence that names the file and the nodes for a node that the file lacks, one without a mesh, a mesh with a skin, morph targets, copies or levels of detail, meshes that are no closed solids and a result without a face, and the errors of the glTF reader and of `GltfRepacker` for a file they refuse.
class BooleanBaker final {
  public:
    // What the boolean does with the two meshes. The type `BooleanBake` of the type registry describes it.
    struct Options {
        graphics3d::MeshBooleans3D::Operation operation = graphics3d::MeshBooleans3D::Operation::Union;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // The model in the content of the app folder, the file of the content that takes the result, which may be the model itself, and the names of the node that takes the result and of the node that combines with it.
    struct Request {
        std::filesystem::path app;
        std::string model;
        std::string output;
        std::string node;
        std::string with;
        Options options;
    };

    // The triangles of both meshes before and those of the result.
    struct Result {
        std::size_t trianglesBefore = 0;
        std::size_t triangles = 0;
        // The extensions that the file no longer holds, since the bake could not follow what they name.
        std::vector<std::string> droppedExtensions;
    };

    [[nodiscard]] static Result bake(const Request& request);

  private:
    [[nodiscard]] static std::size_t findNode(const gltf::GltfDocument3D& document, std::string_view name);

    // Returns why the mesh of a node cannot combine with another, as the end of a sentence, or nothing for one that can.
    [[nodiscard]] static std::string findReason(const gltf::GltfDocument3D& document, std::size_t node);
    [[nodiscard]] static math::Mat4 getPlace(const gltf::GltfDocument3D& document, std::size_t node);
    [[nodiscard]] static graphics3d::MeshData3D combine(const gltf::GltfDocument3D& document, const Request& request, const graphics3d::MeshData3D& first, const graphics3d::MeshData3D& second, const math::Mat4& transform);

    // The primitives of both meshes in the order of the material slots of the result.
    [[nodiscard]] static core::Json joinPrimitives(const core::Json& first, const graphics3d::MeshData3D& data, const core::Json& second);
};

} // namespace haylen::tools::model
