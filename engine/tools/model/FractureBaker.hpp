#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Fracture3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "model/GltfFileWriter.hpp"

namespace haylen::tools::model {

// Bakes the pieces that a node of a glTF file of an app breaks into, the Voronoi cells of the convex hull of its mesh, and writes them into the file: each piece becomes a mesh with flat normals and the material of the mesh of the node, and a root node of a scene of its own, named after the node, whose `extras` name the node in `fracture.node`, so nothing that shows the scenes of the file shows the pieces, and `physics3d::Fracture3D::piecesFromGltf` finds them. A GLB file keeps its binary chunk and a `.gltf` file its buffers. Throws `std::invalid_argument` with a sentence that names the file and the node for a node that the file lacks, a node without a mesh, a flat mesh, a mesh too thin to split and a file that already holds pieces of the node, and the errors of the glTF reader for a file it refuses.
class FractureBaker final {
  public:
    // The pieces to split the node into, the seed of the points of their cells, and the thinnest piece in whole millimeters. The type `FractureBake` of the type registry describes them.
    struct Options {
        std::size_t pieces = 12;
        std::uint64_t seed = 1;
        std::uint32_t minPieceMillimeters = 50;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // The node that the baker split and the pieces it made.
    struct Result {
        std::size_t node = 0;
        std::size_t pieces = 0;
    };

    // Bakes the node named `node` of the file at `model` of the content of the app folder and writes the result at `output` of the content, which may be the same file.
    [[nodiscard]] static Result bake(const std::filesystem::path& app, std::string_view model, std::string_view output, std::string_view node, const Options& options);

  private:
    [[nodiscard]] static std::size_t findNode(const gltf::GltfDocument3D& document, std::string_view name);
    [[nodiscard]] static std::shared_ptr<const physics3d::CollisionShape3D> makeSolid(const physics3d::Backend3D& backend, const gltf::GltfDocument3D& document, std::size_t node);
    static void writePieces(GltfFileWriter& writer, const gltf::GltfDocument3D& document, std::size_t node, const std::vector<physics3d::Fracture3D::Piece>& pieces);
};

} // namespace haylen::tools::model
