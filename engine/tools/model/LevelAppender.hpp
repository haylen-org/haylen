#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::tools::model {

// Adds the levels of detail that `LevelBuilder` finds to a glTF file that no profile prepares, and leaves everything else in it as it is: the levels take the vertices of their mesh and bring only the corners of their triangles, in accessors and nodes behind those of the file, so every index of the file, also one inside an extension that Haylen does not know, still names what it named.
class LevelAppender final {
  public:
    // What became of a mesh: its vertices, which stay as they are, its triangles and those of each level that it gained, or the reason it gained none, empty for a mesh whose shape is worth no level.
    struct Mesh {
        std::size_t mesh = 0;
        std::size_t vertices = 0;
        std::vector<std::size_t> triangles;
        std::string kept;

        // Whether the last level still holds more triangles than a far mesh is worth, since every simpler shape of the mesh showed.
        [[nodiscard]] bool isHeavy() const noexcept {
            constexpr std::size_t kHeavy = 1000;
            return !triangles.empty() && triangles.back() > kHeavy;
        }
    };

    LevelAppender() = delete;

    // Writes the model of the package at `output`, as it is when none of its meshes gains a level, or when the file requires an extension that only the code of an app reads, whose meshes the result then leaves out. Throws the errors of the glTF reader for a file that it refuses.
    static std::vector<Mesh> append(const io::Package& package, std::string_view model, const std::filesystem::path& output);

    // Whether a node of the mesh already has levels of detail, or is one of another node.
    [[nodiscard]] static bool hasLevels(const gltf::GltfDocument3D& document, std::size_t mesh);

  private:
    [[nodiscard]] static bool needsTheApp(const core::Json& json);

    // Returns why a mesh keeps its one level, as the end of a sentence, or nothing for one that may gain levels.
    [[nodiscard]] static std::string findReason(const gltf::GltfDocument3D& document, std::size_t mesh);

    // The vertices of the primitives one after another, in the order of the file, with the first vertex of each.
    struct Vertices {
        graphics3d::MeshData3D data;
        std::vector<std::size_t> firsts;
        std::vector<std::size_t> counts;
    };

    [[nodiscard]] static Vertices read(const gltf::GltfDocument3D& document, std::size_t mesh);
};

} // namespace haylen::tools::model
