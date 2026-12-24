#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "3d/physics/GltfPhysicsParser3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/GltfFileWriter.hpp"

namespace haylen::tools::model {

// Bakes the colliders of a glTF file of an app that a dynamic body cannot take, the triangle meshes of the colliders inside the bodies that move by their own motion, into convex hulls with V-HACD, and writes the hulls into the file through `KHR_physics_rigid_bodies`: each hull becomes a mesh of its points and a child of the node of the collider whose collider is the hull of that mesh, with the material and the filter of the collider, which the node no longer has. A GLB file keeps its binary chunk and a `.gltf` file its buffers, and the points of the hulls go into a buffer of their own, a `data:` URI. Throws `std::invalid_argument` with a sentence that names the file and the node for a file without such colliders and a hull too thin for the physics, and the errors of the glTF reader for a file it refuses.
class CollisionBaker final {
  public:
    // The most hulls of one collider, the voxels that the mesh fills to find them and the most points of one hull, which V-HACD takes. The type `CollisionBake` of the type registry describes them.
    struct Options {
        std::uint32_t maxHulls = 64;
        std::uint32_t resolution = 400000;
        std::uint32_t maxVertices = 64;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // A collider that the baker split, by its node, and the hulls it made.
    struct Split {
        std::size_t node = 0;
        std::size_t hulls = 0;
    };

    // Bakes the file at `model` of the content of the app folder and writes the result at `output` of the content, which may be the same file.
    [[nodiscard]] static std::vector<Split> bake(const std::filesystem::path& app, std::string_view model, std::string_view output, const Options& options);

  private:
    using Parser = physics3d::GltfPhysicsParser3D;

    // A hull as the points of its corners.
    using Hull = std::vector<math::Vec3>;

    [[nodiscard]] static std::vector<std::size_t> findTargets(const gltf::GltfDocument3D& document, const Parser::Description& description);
    [[nodiscard]] static std::vector<Hull> decompose(const gltf::GltfDocument3D& document, std::size_t node, std::size_t mesh, const Options& options);
    static void writeHulls(GltfFileWriter& writer, std::size_t node, const std::vector<Hull>& hulls);
};

} // namespace haylen::tools::model
