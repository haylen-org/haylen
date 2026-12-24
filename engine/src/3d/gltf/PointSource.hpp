#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "3d/gltf/MeshSource.hpp"
#include "haylen/3d/gltf/Document.hpp"

namespace haylen::gltf {

// The points of a primitive with an octree, whose bytes stay in the file until a view needs the points of a node. It never changes once it is made, so workers read through it while the app draws.
class PointSource final {
  public:
    // Takes what the document says of the primitive before its accessors let go of their bytes.
    PointSource(const Document& document, const Mesh::Primitive& primitive, std::span<const MeshSource::File> bufferFiles);

    // Whether a file can leave the points of a primitive out, which holds an octree and whose positions, normals and colors lie in a file one after another, neither compressed nor sparse.
    [[nodiscard]] static bool holds(const Document& document, const Mesh::Primitive& primitive);

    // Reads points one after another into a document whose one primitive holds them alone, on a worker of the I/O pool. Throws `io::PackageReader::Waiting` where the reads cannot wait and `std::runtime_error` for a file that ends early.
    [[nodiscard]] Document read(std::uint64_t first, std::uint64_t count) const;

    // Whether the bytes after an offset of a file, where a read stopped, have not arrived yet.
    [[nodiscard]] bool isWaiting(std::uint64_t offset) const noexcept;

  private:
    // The attributes that a cloud draws.
    [[nodiscard]] static bool draws(const Mesh::Attribute& attribute) noexcept;

    Document file;
    std::vector<MeshSource::File> files;
};

} // namespace haylen::gltf
