#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "model/LightmapPages.hpp"
#include "model/StillNodes.hpp"

namespace haylen::tools::model {

// Finds what takes a lightmap in the scene that a glTF file shows: every copy of a mesh with a lit material that stands still. It keeps the second texture coordinates of a mesh that serve a lightmap of its size, makes them for every other mesh, and gives each copy as many texels as it is large in the scene.
class LightmapCopies final {
  public:
    // The texels for each meter of a surface and the longest side of a page.
    struct Options {
        float density = 0.0F;
        int size = 0;
    };

    // A mesh of the file with the coordinates of its lightmap.
    struct Mesh {
        std::size_t source = 0;
        graphics3d::MeshData3D data{};
    };

    // A copy in the scene with the texels that it takes, none for one that a scale of 0 hides.
    struct Copy {
        math::Mat4 matrix{};
        LightmapPages::Size size{};
    };

    // A node with its mesh among the meshes and its copies, more than one only where the node places copies of its mesh.
    struct Node {
        std::size_t source = 0;
        std::size_t mesh = 0;
        std::vector<Copy> copies{};
    };

    // A node whose mesh takes no lightmap, with the reason as the end of a sentence about the node.
    struct Skipped {
        std::string name{};
        std::string reason{};
    };

    // Throws `std::invalid_argument` with a sentence that names the mesh for one whose copy does not fit a page.
    LightmapCopies(const gltf::GltfDocument3D& source, const graphics3d::ModelData3D& data, const StillNodes& stillNodes, const Options& settings);

    [[nodiscard]] std::span<const Mesh> getMeshes() const noexcept {
        return meshes;
    }
    [[nodiscard]] std::span<const Node> getNodes() const noexcept {
        return nodes;
    }
    [[nodiscard]] std::span<const Skipped> getSkipped() const noexcept {
        return skipped;
    }

    // The names of the nodes whose materials need the coordinates of the file, in which the parts of the mesh lie too close for the texels of a copy.
    [[nodiscard]] std::span<const std::string> getCrowded() const noexcept {
        return crowded;
    }

  private:
    // The texels between the charts of the coordinates that the bake makes, which two charts share, and the shortest side of a region.
    static constexpr int kPadding = 4;
    static constexpr int kMinSide = 4;

    void addMesh(std::size_t mesh, std::vector<Node> users);

    // Whether a material of the mesh takes light, in any variant of the materials of the file.
    [[nodiscard]] bool isLit(std::size_t mesh) const;

    // Whether the materials of the mesh draw without a surface shader or an impostor of their own, which read no lightmap.
    [[nodiscard]] bool readsLightmap(std::size_t mesh) const;

    // Whether a material that draws the mesh reads its second set of texture coordinates.
    [[nodiscard]] bool readsSecondSet(std::size_t mesh) const;
    [[nodiscard]] std::vector<std::size_t> getMaterials(std::size_t mesh) const;

    // Gives the mesh new coordinates, in which the copy that shrinks it most takes the texels that the density asks for, and gives every copy the size of its region by its scale against that one.
    void unwrap(graphics3d::MeshData3D& mesh, std::size_t source, std::span<Node> users) const;

    // Gives every copy the size of its region in the coordinates that the mesh has.
    void measure(const graphics3d::MeshData3D& mesh, std::size_t source, std::span<Node> users) const;

    // Whether the parts of the mesh lie too close in the texels of a measured copy.
    [[nodiscard]] static bool isCrowded(const graphics3d::MeshData3D& mesh, const Node& user);
    [[nodiscard]] LightmapPages::Size getSize(double width, double height, std::size_t mesh) const;
    [[nodiscard]] std::string describe(std::size_t mesh) const;
    [[noreturn]] void refuse(std::size_t mesh) const;

    const gltf::GltfDocument3D& document;
    const graphics3d::ModelData3D& model;
    Options options{};
    std::vector<Mesh> meshes;
    std::vector<Node> nodes;
    std::vector<Skipped> skipped;
    std::vector<std::string> crowded;
};

} // namespace haylen::tools::model
