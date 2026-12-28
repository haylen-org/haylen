#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "3d/gltf/BufferTrimmer3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"

namespace haylen::io {
class PackageReader;
} // namespace haylen::io

namespace haylen::gltf {

// The meshes of the levels of detail of a glTF file whose bytes stay in the file until something asks for them. It holds what the file says of those meshes, with the accessors and the buffer views that they read, and never changes once it is made, so workers read through it while the app draws.
class MeshSource3D final {
  public:
    // Where the bytes of a buffer start in the file that holds them, or no file for a buffer that no mesh of the source reads.
    struct File {
        std::shared_ptr<io::PackageReader> reader{};
        std::uint64_t offset = 0;
    };

    MeshSource3D(const GltfDocument3D& document, std::span<const std::size_t> meshes, std::vector<File> bufferFiles, const GltfLimits3D& value);

    // The meshes that a file can leave out until a view comes near: those of every level but the lowest of each node with levels of detail, when nothing else draws them, their primitives are triangles with the same attributes and morph targets in every level, and their bytes lie in a file. Each level of a node counts the meshes of the lowest ones too, since a level brings those under it.
    struct Finer {
        // The meshes that stay in the file.
        std::vector<std::size_t> meshes{};

        // The same meshes with those of the lowest levels of their nodes.
        std::vector<std::size_t> levels{};
    };
    [[nodiscard]] static Finer findFiner(const GltfDocument3D& document);

    // Whether each mesh draws only as a level of detail of a node, whose mesh brings its triangles.
    [[nodiscard]] static std::vector<bool> findLevelMeshes(const GltfDocument3D& document);

    // Lets the accessors that only the meshes and the points with a source read go of their bytes, so the document no longer reads them.
    static void release(GltfDocument3D& document);

    // Reads the bytes of meshes of the source into a document that holds them at their places in the file and nothing else, on a worker of the I/O pool. Throws `io::PackageReader::Waiting` where the reads cannot wait and `GltfReadError3D` for a file that ends early.
    [[nodiscard]] GltfDocument3D read(std::span<const std::size_t> meshes) const;

    // Decodes the compressed bytes of what `read` returned and checks its data, as `GltfReader3D::finish` does, on a worker of the task pool.
    void finish(GltfDocument3D& document) const;

    // Whether the bytes after an offset of a file, where a read stopped, have not arrived yet.
    [[nodiscard]] bool isWaiting(std::uint64_t offset) const noexcept;

    // Reads ranges of a file into the bytes of a buffer that they were laid out for.
    static void readRanges(const File& file, std::span<const BufferTrimmer3D::Range> ranges, GltfBuffer3D& buffer);

    // Whether the bytes of a buffer view lie in the file or in one beside it.
    [[nodiscard]] static bool isInFile(const GltfDocument3D& document, std::size_t bufferView);

  private:
    // The levels of detail of a node: its mesh and the mesh of each lower level.
    struct Levels {
        std::size_t node = 0;
        std::vector<std::size_t> meshes{};
    };

    // The names of the attributes of a primitive, followed by those of each morph target.
    using Names = std::vector<std::vector<std::string>>;

    // Copies the meshes with what they read, each accessor and buffer view once.
    [[nodiscard]] static GltfDocument3D extract(const GltfDocument3D& document, std::span<const std::size_t> meshes);
    static void takeAccessor(const GltfDocument3D& document, std::size_t& accessor, std::vector<std::optional<std::size_t>>& accessors, std::vector<std::optional<std::size_t>>& views, GltfDocument3D& into);
    static void takeView(const GltfDocument3D& document, std::size_t& view, std::vector<std::optional<std::size_t>>& views, GltfDocument3D& into);

    // The accessors that the meshes and the points that the document holds, the instances, the skins and the animations read.
    [[nodiscard]] static std::vector<bool> findKept(const GltfDocument3D& document);
    [[nodiscard]] static std::vector<Levels> listLevels(const GltfDocument3D& document);
    [[nodiscard]] static std::vector<bool> findDrawnAlone(const GltfDocument3D& document, std::span<const Levels> levels);

    // Gives the meshes of the levels a number for the names of their attributes and their morph targets, equal for meshes that hold the same ones, and none to a mesh whose primitives differ, draw no triangles or lie outside the files.
    [[nodiscard]] static std::vector<std::optional<std::size_t>> listKinds(const GltfDocument3D& document, std::span<const Levels> levels);
    [[nodiscard]] static std::optional<Names> findNames(const GltfDocument3D& document, const GltfMesh3D& mesh);
    [[nodiscard]] static bool isInFile(const GltfDocument3D& document, const GltfMesh3D::Primitive& primitive);
    [[nodiscard]] static bool staysInFile(const GltfMesh3D& mesh, const GltfMesh3D::Primitive& primitive) noexcept;

    GltfDocument3D file;
    std::vector<File> files;
    GltfLimits3D limits;
};

} // namespace haylen::gltf
